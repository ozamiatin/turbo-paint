/*
 * BGIPAINT - Turbo C++ BGI Graphics Paint Application
 * Win95 style: Mouse + Menu + Toolbar + Canvas + File I/O
 * Enhanced: Custom cursors, pictogram toolbar, grid, brush size
 * Compile: Turbo C++ 3.0 / Borland C++ 3.1  VGA 640x480
 * Pure 7-bit ASCII - safe for DOS editors
 *
 * CUSTOM CURSORS (INT 33h func 9):
 *   Arrow    - outside canvas / normal
 *   Pencil   - PEN tool on canvas
 *   Cross    - LIN/RCT/ELP/FIL tools on canvas
 *   Eraser   - ERS tool on canvas
 *   Each cursor = 32 bytes AND mask + 32 bytes XOR mask
 *   (16 rows x 2 bytes each, high bit = leftmost pixel)
 *
 * TOOLBAR PICTOGRAMS: 16x16 monochrome bitmaps hardcoded
 * GRID: toggle G key, dotted overlay every GRID_SZ pixels
 * BRUSH SIZE: 1/2/3/4 px selector, small panel in toolbar
 * MENU: fixed cumulative title X positions
 */

#include <graphics.h>
#include <stdlib.h>
#include <stdio.h>
#include <conio.h>
#include <dos.h>
#include <string.h>

/* ---- EGA colors ---- */
#define C_DESKTOP   CYAN
#define C_FACE      LIGHTGRAY
#define C_HILIGHT   WHITE
#define C_SHADOW    DARKGRAY
#define C_DKSHADOW  BLACK
#define C_WHITE     WHITE
#define C_BLACK     BLACK
#define C_TITLEBAR  BLUE
#define C_TITLEBAR2 LIGHTBLUE
#define C_TITLETEXT WHITE
#define C_SELECTED  BLUE
#define C_SELTEXT   WHITE
#define C_GRID      DARKGRAY

/* ---- Layout ---- */
#define WIN_W       620
#define WIN_H       460
#define TITLEBAR_H  22
#define MENUBAR_H   18
#define TOOLBAR_W   42
#define PALETTE_H   28
#define STATUS_H    18
#define GRID_SZ     16   /* grid cell size in pixels */

/* ---- Tool IDs ---- */
#define TOOL_PENCIL  0
#define TOOL_LINE    1
#define TOOL_RECT    2
#define TOOL_ELLIPSE 3
#define TOOL_FILL    4
#define TOOL_ERASER  5
#define TOOL_COUNT   6

/* ---- Menu ---- */
#define MENU_NONE  -1
#define MENU_FILE   0
#define MENU_EDIT   1
#define MENU_HELP   2
#define MENU_COUNT  3

/* ---- Brush / swatch ---- */
#define BTN_W  32
#define BTN_H  24
#define SW_W   16
#define SW_H   16

/* ---- Cursor shape IDs ---- */
#define CUR_ARROW   0
#define CUR_PENCIL  1
#define CUR_CROSS   2
#define CUR_ERASER  3
#define CUR_COUNT   4

/* ---- Global window position ---- */
int winX = 10;
int winY = 10;

/* ==================================================
   WIN95 PRIMITIVES
   ================================================== */
void raise3D(int x1,int y1,int x2,int y2)
{
    setcolor(C_HILIGHT);
    line(x1,y1,x2-1,y1); line(x1,y1,x1,y2-1);
    setcolor(C_DKSHADOW);
    line(x2,y1,x2,y2);   line(x1,y2,x2,y2);
    setcolor(C_FACE);
    line(x1+1,y1+1,x2-2,y1+1); line(x1+1,y1+1,x1+1,y2-2);
    setcolor(C_SHADOW);
    line(x2-1,y1+1,x2-1,y2-1); line(x1+1,y2-1,x2-1,y2-1);
}
void sink3D(int x1,int y1,int x2,int y2)
{
    setcolor(C_SHADOW);
    line(x1,y1,x2-1,y1); line(x1,y1,x1,y2-1);
    setcolor(C_HILIGHT);
    line(x2,y1,x2,y2);   line(x1,y2,x2,y2);
    setcolor(C_DKSHADOW);
    line(x1+1,y1+1,x2-2,y1+1); line(x1+1,y1+1,x1+1,y2-2);
    setcolor(C_FACE);
    line(x2-1,y1+1,x2-1,y2-1); line(x1+1,y2-1,x2-1,y2-1);
}
void drawBtn(int x,int y,int w,int h,char *lbl,int pressed)
{
    setfillstyle(SOLID_FILL,C_FACE);
    bar(x+1,y+1,x+w-1,y+h-1);
    if(pressed) sink3D(x,y,x+w,y+h);
    else        raise3D(x,y,x+w,y+h);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(CENTER_TEXT,CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(x+w/2,y+h/2,lbl);
}
int hitR(int mx,int my,int x,int y,int w,int h)
{ return (mx>=x&&mx<=x+w&&my>=y&&my<=y+h); }

/* ==================================================
   CUSTOM MOUSE CURSORS via INT 33h func 9
   Format: 64 bytes = 32 AND mask + 32 XOR mask
   Each mask: 16 rows x 2 bytes (big-endian uint16)
   AND=1 means background shows through
   XOR=1 means pixel is toggled after AND
   Result: pixel = (screen AND andMask) XOR xorMask
   For solid black pixel:  AND=0, XOR=0
   For solid white pixel:  AND=0, XOR=1
   For transparent:        AND=1, XOR=0
   For inverted:           AND=1, XOR=1
   ================================================== */

/* Cursor data: [CUR_COUNT][64] */
/* Each row shown as 16-bit hex, high bit = left pixel */
unsigned int cursorData[CUR_COUNT][32] = {
    /* ARROW hotspot=(0,0) - classic Win95 arrow */
    {
        0x7FFF, 0x3FFF, 0x1FFF, 0x0FFF,
        0x07FF, 0x03FF, 0x01FF, 0x00FF,
        0x007F, 0x003F, 0x01FF, 0x00FF,
        0x10FF, 0x30FF, 0x78FF, 0xF9FF,
        0x0000, 0x0000, 0x4000, 0x6000,
        0x7000, 0x7800, 0x7C00, 0x7E00,
        0x7F00, 0x7F80, 0x7C00, 0x6E00,
        0x4600, 0x0600, 0x0200, 0x0000
    },
    /* PENCIL hotspot=(0,15) - nearest neighbor from pencil.png */
    {
        0xFFFF, 0xFFFF, 0xFFE3, 0xFFD3,
        0xFF8B, 0xFF07, 0xFE0F, 0xFC1F,
        0xF83F, 0xF87F, 0xECFF, 0xC7FF,
        0xC3FF, 0xC7FF, 0xFFFF, 0xFFFF,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000
    },
    /* CROSSHAIR hotspot=(7,7) - symmetric 7px arms */
    {
        0xFEFF, 0xFEFF, 0xFEFF, 0xFEFF,
        0xFEFF, 0xFEFF, 0xFEFF, 0x0101,
        0xFEFF, 0xFEFF, 0xFEFF, 0xFEFF,
        0xFEFF, 0xFEFF, 0xFEFF, 0xFFFF,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000
    },
    /* ERASER hotspot=(7,7) - dashed rect, white fill, transparent outside */
    {
        0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
        0xF557, 0xF00F, 0xE007, 0xF00F,
        0xE007, 0xF00F, 0xE007, 0xF557,
        0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
        0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0FF0, 0x0FF0, 0x0FF0,
        0x0FF0, 0x0FF0, 0x0FF0, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000
    }
};

/* Hotspot positions for each cursor */
int curHotX[CUR_COUNT] = {0,  2, 7, 7};
int curHotY[CUR_COUNT] = {0, 13, 7, 7};

/* Set cursor shape via INT 33h func 9 */
/* In TC++ we need to pass ES:DX pointing to the mask data */
void setCursor(int id)
{
    union  REGS  r;
    struct SREGS sr;

    if (id < 0 || id >= CUR_COUNT) id = CUR_ARROW;

    r.x.ax = 9;
    r.x.bx = curHotX[id];
    r.x.cx = curHotY[id];
    /* DX = offset of cursorData[id], ES = its segment */
    r.x.dx = FP_OFF(cursorData[id]);
    sr.es  = FP_SEG(cursorData[id]);
    int86x(0x33, &r, &r, &sr);
}

/* Reset to default arrow */
void resetCursor()
{
    /* Reinit mouse driver resets cursor to default */
    /* Use func 9 with arrow data instead */
    setCursor(CUR_ARROW);
}

/* ==================================================
   TOOLBAR PICTOGRAMS
   16x16 monochrome bitmaps, 1=draw, 0=background
   Stored as 16 unsigned ints (rows), high bit = left
   ================================================== */
unsigned int toolIcon[TOOL_COUNT][16] = {
    /* PENCIL - nearest neighbor from pencil.png */
    { 0x0000,0x0000,0x001C,0x002C,
      0x0074,0x00F8,0x01F0,0x03E0,
      0x07C0,0x0780,0x1300,0x3800,
      0x3C00,0x3800,0x0000,0x0000 },
    /* LINE */
    { 0x8000,0x4000,0x2000,0x1000,
      0x0800,0x0400,0x0200,0x0100,
      0x0080,0x0040,0x0020,0x0010,
      0x0008,0x0004,0x0002,0x0001 },
    /* RECT */
    { 0xFFFF,0x8001,0x8001,0x8001,
      0x8001,0x8001,0x8001,0x8001,
      0x8001,0x8001,0x8001,0x8001,
      0x8001,0x8001,0x8001,0xFFFF },
    /* ELLIPSE */
    { 0x07E0,0x1818,0x2004,0x4002,
      0x8001,0x8001,0x8001,0x8001,
      0x8001,0x8001,0x8001,0x4002,
      0x2004,0x1818,0x07E0,0x0000 },
    /* FILL - bucket shape */
    { 0x0180,0x03C0,0x07E0,0x0FF0,
      0x1FF8,0x3FFC,0x7FFE,0x7FFE,
      0x3FFC,0x1FF8,0x0FF0,0x07E0,
      0x03C0,0x0180,0x0000,0x0000 },
    /* ERASER - rectangle with E */
    { 0x7FFE,0x4002,0x4002,0x47C2,
      0x4002,0x47C2,0x4002,0x47C2,
      0x4002,0x4002,0x4002,0x4002,
      0x4002,0x4002,0x4002,0x7FFE }
};

/* Draw a 16x16 icon at screen position (px,py) */
/* fg=icon color, bg=background color */
void drawIcon(int px,int py,unsigned int *icon,int fg,int bg)
{
    int row,col;
    unsigned int mask;
    for (row=0;row<16;row++){
        mask=0x8000;
        for (col=0;col<16;col++){
            putpixel(px+col,py+row,(icon[row]&mask)?fg:bg);
            mask>>=1;
        }
    }
}

/* ==================================================
   CLASS: Mouse
   ================================================== */
class Mouse {
public:
    int ok,x,y,lb,rb,lastLb,lastRb;
    int curShape;

    Mouse();
    void show();
    void hide();
    void poll();
    void setCursorShape(int id);
    int  clicked()      { return ( lb&&!lastLb); }
    int  released()     { return (!lb&& lastLb); }
    int  rightClicked() { return ( rb&&!lastRb); }
};

Mouse::Mouse()
{
    union REGS r;
    r.x.ax=0; int86(0x33,&r,&r);
    ok=(r.x.ax==0xFFFF)?1:0;
    x=y=lb=rb=lastLb=lastRb=0;
    curShape=CUR_ARROW;
}
void Mouse::show()
{ union REGS r; if(!ok)return; r.x.ax=1; int86(0x33,&r,&r); }
void Mouse::hide()
{ union REGS r; if(!ok)return; r.x.ax=2; int86(0x33,&r,&r); }
void Mouse::poll()
{
    union REGS r;
    if(!ok){lb=rb=0;return;}
    r.x.ax=3; int86(0x33,&r,&r);
    x=r.x.cx; y=r.x.dx;
    lastLb=lb; lastRb=rb;
    lb=(r.x.bx&1)?1:0;
    rb=(r.x.bx&2)?1:0;
}
void Mouse::setCursorShape(int id)
{
    if(id==curShape) return;
    curShape=id;
    hide();
    setCursor(id);
    show();
}

/* ==================================================
   CLASS: MenuBar
   ================================================== */
class MenuBar {
public:
    int  activeMenu, barY, hoverItem;
    int  tw[MENU_COUNT];
    char *titles[MENU_COUNT];
    char *items[MENU_COUNT][6];
    int  itemCount[MENU_COUNT];

    MenuBar();
    void setBarY(int y){ barY=y; }
    int  titleX(int m);
    int  dropX(int m)  { return titleX(m); }
    int  dropY()       { return barY+MENUBAR_H; }
    int  dropW()       { return 90; }
    int  itemH()       { return 14; }

    void draw();
    void drawDrop(int m);
    void drawItemHL(int m,int i,int on);
    int  hitTitle(int mx,int my,int *m);
    int  hitItem(int mx,int my,int menu,int *i);
};

MenuBar::MenuBar()
{
    activeMenu=MENU_NONE; hoverItem=-1;
    titles[0]="File"; titles[1]="Edit"; titles[2]="Help";
    tw[0]=38; tw[1]=38; tw[2]=38;

    items[0][0]="New";    items[0][1]="Open";
    items[0][2]="Save";   items[0][3]="Save As";
    items[0][4]="Exit";   itemCount[0]=5;
    items[1][0]="Clear";
    itemCount[1]=1;
    items[2][0]="About";  itemCount[2]=1;
}

int MenuBar::titleX(int m)
{
    int x=winX+4,i;
    for(i=0;i<m;i++) x+=tw[i];
    return x;
}

void MenuBar::draw()
{
    int i,tx;
    setfillstyle(SOLID_FILL,C_FACE);
    bar(winX+2,barY,winX+WIN_W-2,barY+MENUBAR_H);
    setcolor(C_SHADOW);
    line(winX+2,barY+MENUBAR_H,winX+WIN_W-2,barY+MENUBAR_H);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    for(i=0;i<MENU_COUNT;i++){
        tx=titleX(i);
        if(i==activeMenu){
            setfillstyle(SOLID_FILL,C_SELECTED);
            bar(tx,barY+1,tx+tw[i]-2,barY+MENUBAR_H-1);
            setcolor(C_SELTEXT);
        } else setcolor(C_BLACK);
        outtextxy(tx+4,barY+MENUBAR_H/2,titles[i]);
    }
}

void MenuBar::drawDrop(int m)
{
    int i,dx=dropX(m),dy=dropY(),dw=dropW(),ih=itemH();
    int cnt=itemCount[m];
    setfillstyle(SOLID_FILL,C_DKSHADOW);
    bar(dx+3,dy+cnt*ih+1,dx+dw+3,dy+cnt*ih+3);
    bar(dx+dw+1,dy+3,dx+dw+3,dy+cnt*ih);
    setfillstyle(SOLID_FILL,C_WHITE);
    bar(dx,dy,dx+dw,dy+cnt*ih);
    raise3D(dx,dy,dx+dw,dy+cnt*ih);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    for(i=0;i<cnt;i++){
        setfillstyle(SOLID_FILL,C_WHITE);
        bar(dx+1,dy+i*ih+1,dx+dw-1,dy+(i+1)*ih-1);
        setcolor(C_BLACK);
        outtextxy(dx+6,dy+i*ih+ih/2,items[m][i]);
    }
}

void MenuBar::drawItemHL(int m,int i,int on)
{
    int dx=dropX(m),dy=dropY()+i*itemH(),dw=dropW(),ih=itemH();
    setfillstyle(SOLID_FILL,on?C_SELECTED:C_WHITE);
    bar(dx+1,dy+1,dx+dw-1,dy+ih-1);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    setcolor(on?C_SELTEXT:C_BLACK);
    outtextxy(dx+6,dy+ih/2,items[m][i]);
}

int MenuBar::hitTitle(int mx,int my,int *m)
{
    int i,tx;
    if(my<barY||my>barY+MENUBAR_H) return 0;
    for(i=0;i<MENU_COUNT;i++){
        tx=titleX(i);
        if(mx>=tx&&mx<=tx+tw[i]-2){ *m=i; return 1; }
    }
    return 0;
}

int MenuBar::hitItem(int mx,int my,int menu,int *idx)
{
    int dx=dropX(menu),dy=dropY(),dw=dropW();
    int ih=itemH(),cnt=itemCount[menu],i;
    if(mx<dx||mx>dx+dw||my<dy||my>dy+cnt*ih) return 0;
    i=(my-dy)/ih;
    if(i<0||i>=cnt) return 0;
    *idx=i; return 1;
}

/* ==================================================
   CLASS: Toolbar
   With pictogram icons and brush size selector
   ================================================== */
class Toolbar {
public:
    int curTool, brushSize;
    int x, y, w, h;
    int bx[TOOL_COUNT], by[TOOL_COUNT];
    /* Brush size buttons: 1/2/3/4 */
    int sbx, sby;

    Toolbar() { curTool=TOOL_PENCIL; brushSize=1; }
    void setPos(int ax,int ay,int aw,int ah);
    void draw();
    int  hitTool(int mx,int my,int *t);
    int  hitBrush(int mx,int my,int *sz);
};

void Toolbar::setPos(int ax,int ay,int aw,int ah)
{
    int i; x=ax; y=ay; w=aw; h=ah;
    for(i=0;i<TOOL_COUNT;i++){
        bx[i]=ax+(aw-BTN_W)/2;
        by[i]=ay+4+i*(BTN_H+4);
    }
    /* Brush size panel below tools */
    sbx=ax+2;
    sby=by[TOOL_COUNT-1]+BTN_H+10;
}

void Toolbar::draw()
{
    int i,ix,iy;
    char sz[2]="1";

    setfillstyle(SOLID_FILL,C_FACE);
    bar(x,y,x+w,y+h);
    sink3D(x,y,x+w,y+h);

    /* Tool buttons with icons */
    for(i=0;i<TOOL_COUNT;i++){
        setfillstyle(SOLID_FILL,C_FACE);
        bar(bx[i]+1,by[i]+1,bx[i]+BTN_W-1,by[i]+BTN_H-1);
        if(i==curTool) sink3D(bx[i],by[i],bx[i]+BTN_W,by[i]+BTN_H);
        else           raise3D(bx[i],by[i],bx[i]+BTN_W,by[i]+BTN_H);
        /* Center the 16x16 icon in the button */
        ix=bx[i]+(BTN_W-16)/2;
        iy=by[i]+(BTN_H-16)/2;
        drawIcon(ix,iy,toolIcon[i],C_BLACK,C_FACE);
    }

    /* Brush size label */
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(CENTER_TEXT,TOP_TEXT);
    setcolor(C_BLACK);
    outtextxy(x+w/2,sby-8,"Sz");

    /* 4 small brush size buttons */
    for(i=0;i<4;i++){
        int bw=8, bh=8;
        int px=sbx+i*(bw+2), py=sby;
        setfillstyle(SOLID_FILL,C_FACE);
        bar(px,py,px+bw,py+bh);
        if(i+1==brushSize) sink3D(px,py,px+bw,py+bh);
        else               raise3D(px,py,px+bw,py+bh);
        /* Draw dot size indicator */
        setfillstyle(SOLID_FILL,C_BLACK);
        if(i==0) putpixel(px+4,py+4,C_BLACK);
        else if(i==1){ bar(px+3,py+3,px+5,py+5); }
        else if(i==2){ bar(px+2,py+2,px+6,py+6); }
        else          { bar(px+1,py+1,px+7,py+7); }
    }
}

int Toolbar::hitTool(int mx,int my,int *t)
{
    int i;
    for(i=0;i<TOOL_COUNT;i++)
        if(hitR(mx,my,bx[i],by[i],BTN_W,BTN_H)){ *t=i; return 1; }
    return 0;
}

int Toolbar::hitBrush(int mx,int my,int *sz)
{
    int i,bw=8,bh=8;
    for(i=0;i<4;i++){
        int px=sbx+i*(bw+2), py=sby;
        if(hitR(mx,my,px,py,bw,bh)){ *sz=i+1; return 1; }
    }
    return 0;
}

/* ==================================================
   CLASS: ColorPalette
   ================================================== */
class ColorPalette {
public:
    int fg,bg,x,y,w,h;
    int egaCol[16];

    ColorPalette();
    void setPos(int ax,int ay,int aw,int ah)
         { x=ax;y=ay;w=aw;h=ah; }
    void draw();
    int  hitSwatch(int mx,int my,int *col);
};

ColorPalette::ColorPalette()
{
    fg=BLACK; bg=WHITE;
    egaCol[0]=BLACK;       egaCol[1]=BLUE;
    egaCol[2]=GREEN;       egaCol[3]=CYAN;
    egaCol[4]=RED;         egaCol[5]=MAGENTA;
    egaCol[6]=BROWN;       egaCol[7]=LIGHTGRAY;
    egaCol[8]=DARKGRAY;    egaCol[9]=LIGHTBLUE;
    egaCol[10]=LIGHTGREEN; egaCol[11]=LIGHTCYAN;
    egaCol[12]=LIGHTRED;   egaCol[13]=LIGHTMAGENTA;
    egaCol[14]=YELLOW;     egaCol[15]=WHITE;
}

void ColorPalette::draw()
{
    int i,sx,sy;
    setfillstyle(SOLID_FILL,C_FACE); bar(x,y,x+w,y+h);
    sink3D(x,y,x+w,y+h);
    setfillstyle(SOLID_FILL,bg);
    bar(x+6,y+6,x+6+SW_W,y+6+SW_H);
    raise3D(x+6,y+6,x+6+SW_W,y+6+SW_H);
    setfillstyle(SOLID_FILL,fg);
    bar(x+2,y+2,x+2+SW_W,y+2+SW_H);
    raise3D(x+2,y+2,x+2+SW_W,y+2+SW_H);
    for(i=0;i<16;i++){
        sx=x+42+i*(SW_W+2); sy=y+(h-SW_H)/2;
        setfillstyle(SOLID_FILL,egaCol[i]);
        bar(sx,sy,sx+SW_W,sy+SW_H);
        raise3D(sx,sy,sx+SW_W,sy+SW_H);
    }
}

int ColorPalette::hitSwatch(int mx,int my,int *col)
{
    int i,sx,sy;
    for(i=0;i<16;i++){
        sx=x+42+i*(SW_W+2); sy=y+(h-SW_H)/2;
        if(hitR(mx,my,sx,sy,SW_W,SW_H)){ *col=egaCol[i]; return 1; }
    }
    return 0;
}

/* ==================================================
   CLASS: Canvas
   ================================================== */
class Canvas {
public:
    int   x,y,w,h;
    int   drawing;
    int   startX,startY,lastX,lastY;
    int   prevX,prevY,hasPrev;
    int   showGrid;

    Canvas();
    ~Canvas();
    void setPos(int ax,int ay,int aw,int ah);
    void clear(int col);
    void drawBorder();
    void drawGrid();

    int  inCanvas(int sx,int sy)
         { return sx>=x&&sx<x+w&&sy>=y&&sy<y+h; }
    int  toCanX(int sx){ return sx-x; }
    int  toCanY(int sy){ return sy-y; }

    /* Thick drawing: draws brush-size strokes */
    void thickPixel(int cx,int cy,int col,int sz);
    void cLine(int x1,int y1,int x2,int y2,int col,int sz);
    void cRect(int x1,int y1,int x2,int y2,int col);
    void cEllipse(int x1,int y1,int x2,int y2,int col);

    void xorShape(int x1,int y1,int x2,int y2,int tool);
    void erasePrev(int tool);
    void drawPrev(int sx,int sy,int tool);

    void fill(int cx,int cy,int fc);

    void mouseDown(int sx,int sy,int tool,int fg,int bg,int sz);
    void mouseMove(int sx,int sy,int tool,int fg,int bg,int sz);
    void mouseUp  (int sx,int sy,int tool,int fg,int bg,int sz);
};

Canvas::Canvas()
{ drawing=0;hasPrev=0;showGrid=0; }
Canvas::~Canvas()
{ /* nothing to free */ }
void Canvas::setPos(int ax,int ay,int aw,int ah)
{
    x=ax;y=ay;w=aw;h=ah;
}

void Canvas::clear(int col)
{ setfillstyle(SOLID_FILL,col); bar(x,y,x+w-1,y+h-1); }

void Canvas::drawBorder()
{ sink3D(x-2,y-2,x+w+2,y+h+2); }

void Canvas::drawGrid()
{
    int gx,gy;
    if(!showGrid) return;
    setcolor(C_GRID);
    setlinestyle(DOTTED_LINE,0,NORM_WIDTH);
    for(gx=x;gx<x+w;gx+=GRID_SZ) line(gx,y,gx,y+h-1);
    for(gy=y;gy<y+h;gy+=GRID_SZ) line(x,gy,x+w-1,gy);
    setlinestyle(SOLID_LINE,0,NORM_WIDTH);
}

/* no undo buffer - dropped to save memory for zoom */

void Canvas::thickPixel(int cx,int cy,int col,int sz)
{
    int half=sz/2;
    if(cx<0||cx>=w||cy<0||cy>=h) return;
    if(sz<=1) { putpixel(x+cx,y+cy,col); return; }
    setfillstyle(SOLID_FILL,col);
    setviewport(x,y,x+w-1,y+h-1,1);
    bar(cx-half,cy-half,cx+half,cy+half);
    setviewport(0,0,639,479,0);
}

void Canvas::cLine(int x1,int y1,int x2,int y2,int col,int sz)
{
    /* For thick lines draw multiple parallel lines */
    int i,half=sz/2;
    setcolor(col);
    setviewport(x,y,x+w-1,y+h-1,1);
    for(i=-half;i<=half;i++){
        /* Alternate horizontal/vertical offset based on slope */
        int dx=x2-x1, dy=y2-y1;
        if(dx*dx>dy*dy) line(x1,y1+i,x2,y2+i);
        else            line(x1+i,y1,x2+i,y2);
    }
    setviewport(0,0,639,479,0);
}

void Canvas::cRect(int x1,int y1,int x2,int y2,int col)
{
    int lx=(x1<x2)?x1:x2, rx=(x1>x2)?x1:x2;
    int ly=(y1<y2)?y1:y2, ry=(y1>y2)?y1:y2;
    setcolor(col);
    setviewport(x,y,x+w-1,y+h-1,1);
    rectangle(lx,ly,rx,ry);
    setviewport(0,0,639,479,0);
}

void Canvas::cEllipse(int x1,int y1,int x2,int y2,int col)
{
    int cx=(x1+x2)/2,cy=(y1+y2)/2;
    int rx=(x1>x2)?(x1-x2)/2:(x2-x1)/2;
    int ry=(y1>y2)?(y1-y2)/2:(y2-y1)/2;
    if(rx<1)rx=1; if(ry<1)ry=1;
    setcolor(col);
    setviewport(x,y,x+w-1,y+h-1,1);
    ellipse(cx,cy,0,360,rx,ry);
    setviewport(0,0,639,479,0);
}

void Canvas::xorShape(int x1,int y1,int x2,int y2,int tool)
{
    int cx,cy,rx,ry,lx,ly;
    setwritemode(XOR_PUT);
    setcolor(WHITE);
    setviewport(x,y,x+w-1,y+h-1,1);
    if(tool==TOOL_LINE){
        line(x1,y1,x2,y2);
    } else if(tool==TOOL_RECT){
        lx=(x1<x2)?x1:x2; rx=(x1>x2)?x1:x2;
        ly=(y1<y2)?y1:y2; ry=(y1>y2)?y1:y2;
        rectangle(lx,ly,rx,ry);
    } else if(tool==TOOL_ELLIPSE){
        cx=(x1+x2)/2; cy=(y1+y2)/2;
        rx=(x1>x2)?(x1-x2)/2:(x2-x1)/2;
        ry=(y1>y2)?(y1-y2)/2:(y2-y1)/2;
        if(rx<1)rx=1; if(ry<1)ry=1;
        ellipse(cx,cy,0,360,rx,ry);
    }
    setviewport(0,0,639,479,0);
    setwritemode(COPY_PUT);
}

void Canvas::erasePrev(int tool)
{
    if(!hasPrev) return;
    xorShape(toCanX(startX),toCanY(startY),
             toCanX(prevX), toCanY(prevY),tool);
    hasPrev=0;
}

void Canvas::drawPrev(int sx,int sy,int tool)
{
    xorShape(toCanX(startX),toCanY(startY),
             toCanX(sx),    toCanY(sy),    tool);
    prevX=sx; prevY=sy; hasPrev=1;
}

#define FSTACK 12000
void Canvas::fill(int cx,int cy,int fc)
{
    int old,nx,ny,top,i;
    int *stk;
    int dx[4]={1,-1,0,0}, dy[4]={0,0,1,-1};
    if(cx<0||cx>=w||cy<0||cy>=h) return;
    old=getpixel(x+cx,y+cy);
    if(old==fc) return;
    stk=(int*)malloc(FSTACK*2*sizeof(int));
    if(!stk) return;
    top=0; stk[0]=cx; stk[1]=cy; top=1;
    putpixel(x+cx,y+cy,fc);
    while(top>0&&top<FSTACK-4){
        top--;
        cx=stk[top*2]; cy=stk[top*2+1];
        for(i=0;i<4;i++){
            nx=cx+dx[i]; ny=cy+dy[i];
            if(nx<0||nx>=w||ny<0||ny>=h) continue;
            if(getpixel(x+nx,y+ny)!=old) continue;
            putpixel(x+nx,y+ny,fc);
            stk[top*2]=nx; stk[top*2+1]=ny; top++;
        }
    }
    free(stk);
}

void Canvas::mouseDown(int sx,int sy,int tool,int fg,int bg,int sz)
{
    if(!inCanvas(sx,sy)) return;
    drawing=1; hasPrev=0;
    startX=sx; startY=sy; lastX=sx; lastY=sy;
    if(tool==TOOL_PENCIL) thickPixel(toCanX(sx),toCanY(sy),fg,sz);
    else if(tool==TOOL_ERASER) thickPixel(toCanX(sx),toCanY(sy),bg,sz);
    else if(tool==TOOL_FILL){ fill(toCanX(sx),toCanY(sy),fg); drawing=0; }
}

void Canvas::mouseMove(int sx,int sy,int tool,int fg,int bg,int sz)
{
    if(!drawing) return;
    if(tool==TOOL_PENCIL){
        if(inCanvas(sx,sy)) cLine(toCanX(lastX),toCanY(lastY),
                                   toCanX(sx),   toCanY(sy),fg,sz);
        lastX=sx; lastY=sy;
    } else if(tool==TOOL_ERASER){
        if(inCanvas(sx,sy)) cLine(toCanX(lastX),toCanY(lastY),
                                   toCanX(sx),   toCanY(sy),bg,sz);
        lastX=sx; lastY=sy;
    } else if(tool==TOOL_LINE||tool==TOOL_RECT||tool==TOOL_ELLIPSE){
        erasePrev(tool);
        if(inCanvas(sx,sy)) drawPrev(sx,sy,tool);
    }
}

void Canvas::mouseUp(int sx,int sy,int tool,int fg,int bg,int sz)
{
    if(!drawing) return;
    drawing=0;
    erasePrev(tool);
    if(sx<x)sx=x; if(sx>=x+w)sx=x+w-1;
    if(sy<y)sy=y; if(sy>=y+h)sy=y+h-1;
    if(tool==TOOL_LINE)
        cLine(toCanX(startX),toCanY(startY),toCanX(sx),toCanY(sy),fg,sz);
    else if(tool==TOOL_RECT)
        cRect(toCanX(startX),toCanY(startY),toCanX(sx),toCanY(sy),fg);
    else if(tool==TOOL_ELLIPSE)
        cEllipse(toCanX(startX),toCanY(startY),toCanX(sx),toCanY(sy),fg);
    /* Redraw grid on top after drawing */
    if(showGrid) drawGrid();
}

/* ==================================================
   CLASS: AppWindow
   ================================================== */
class AppWindow {
public:
    int  running, ok_mouse;
    char title[40], fname[80], status[80];
    int  dragging, dOffX, dOffY, dLastX, dLastY;

    AppWindow(const char *t);
    void drawTitle();
    void drawShell();
    void drawStatus(int mx,int my,int inCv,int cx,int cy,
                    int showGrid,int brushSz);
    void fullRedraw(MenuBar&,Toolbar&,ColorPalette&,Canvas&);

    int  closeBtnX(){ return winX+WIN_W-20; }
    int  closeBtnY(){ return winY+3; }
    int  hitClose(int mx,int my)
         { return hitR(mx,my,closeBtnX(),closeBtnY(),16,TITLEBAR_H-4); }
    int  hitTitle(int mx,int my);
    void startDrag(int mx,int my);
    int  updateDrag(int mx,int my,int lb);
    void clamp();
};

AppWindow::AppWindow(const char *t)
{
    running=1;ok_mouse=0;dragging=0;
    strcpy(title,t);
    strcpy(fname,"untitled.bgp");
    strcpy(status,"Ready  [G]=Grid");
}

void AppWindow::drawTitle()
{
    int tx=winX+2,ty=winY+2,tw=WIN_W-24,th=TITLEBAR_H-2,half=tw/2;
    char buf[80];
    setfillstyle(SOLID_FILL,C_TITLEBAR);  bar(tx,ty,tx+half,ty+th);
    setfillstyle(SOLID_FILL,C_TITLEBAR2); bar(tx+half+1,ty,tx+tw,ty+th);
    setfillstyle(SOLID_FILL,C_DKSHADOW);
    bar(tx+2,ty+3,tx+14,ty+th-3);
    raise3D(tx+2,ty+3,tx+14,ty+th-3);
    sprintf(buf,"%s - %s",title,fname);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    setcolor(C_TITLETEXT);
    outtextxy(tx+20,ty+th/2,buf);
    drawBtn(closeBtnX(),closeBtnY(),16,TITLEBAR_H-4,"X",0);
}

void AppWindow::drawShell()
{
    setfillstyle(SOLID_FILL,C_DESKTOP); bar(0,0,639,479);
    setfillstyle(SOLID_FILL,C_FACE);
    bar(winX,winY,winX+WIN_W,winY+WIN_H);
    raise3D(winX,winY,winX+WIN_W,winY+WIN_H);
    drawTitle();
}

void AppWindow::drawStatus(int mx,int my,int inCv,int cx,int cy,
                            int showGrid,int brushSz)
{
    int sx=winX+2,sy=winY+WIN_H-STATUS_H-1;
    int sw=WIN_W-4,sh=STATUS_H;
    char buf[80];
    setfillstyle(SOLID_FILL,C_FACE); bar(sx,sy,sx+sw,sy+sh);
    sink3D(sx,sy,sx+sw,sy+sh);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    setcolor(C_BLACK);
    if(inCv)
        sprintf(buf,"%s | X:%d Y:%d | Sz:%d | Grid:%s",
                status,mx-cx,my-cy,brushSz,showGrid?"ON":"OFF");
    else
        sprintf(buf,"%s | Sz:%d | Grid:%s",
                status,brushSz,showGrid?"ON":"OFF");
    outtextxy(sx+4,sy+sh/2,buf);
}

void AppWindow::fullRedraw(MenuBar &mb,Toolbar &tb,
                            ColorPalette &pal,Canvas &cv)
{
    drawShell();
    mb.draw();
    tb.draw();
    pal.draw();
    cv.drawBorder();
    drawStatus(0,0,0,cv.x,cv.y,cv.showGrid,tb.brushSize);
}

int AppWindow::hitTitle(int mx,int my)
{
    if(!hitR(mx,my,winX,winY,WIN_W,TITLEBAR_H)) return 0;
    if( hitR(mx,my,closeBtnX(),closeBtnY(),16,TITLEBAR_H-4)) return 0;
    return 1;
}
void AppWindow::startDrag(int mx,int my)
{ dragging=1;dOffX=mx-winX;dOffY=my-winY;dLastX=winX;dLastY=winY; }

int AppWindow::updateDrag(int mx,int my,int lb)
{
    int nx,ny,dx,dy;
    if(!dragging) return 0;
    if(!lb){dragging=0;return 0;}
    nx=mx-dOffX; ny=my-dOffY;
    dx=nx-dLastX; if(dx<0)dx=-dx;
    dy=ny-dLastY; if(dy<0)dy=-dy;
    if(dx>=3||dy>=3){
        winX=nx;winY=ny;clamp();
        dLastX=winX;dLastY=winY;return 1;
    }
    return 0;
}
void AppWindow::clamp()
{
    if(winX<0)winX=0; if(winY<0)winY=0;
    if(winX+WIN_W>639)winX=639-WIN_W;
    if(winY+WIN_H>479)winY=479-WIN_H;
}

/* ==================================================
   FILE I/O
   ================================================== */
void fileSave(const char *fn,Canvas &cv)
{
    FILE *f; int cx,cy,col;
    unsigned char hi,lo;
    f=fopen(fn,"wb"); if(!f) return;
    fputc('B',f);fputc('G',f);fputc('P',f);
    hi=(unsigned char)(cv.w>>8); lo=(unsigned char)(cv.w&0xFF);
    fputc(hi,f);fputc(lo,f);
    hi=(unsigned char)(cv.h>>8); lo=(unsigned char)(cv.h&0xFF);
    fputc(hi,f);fputc(lo,f);
    for(cy=0;cy<cv.h;cy++)
        for(cx=0;cx<cv.w;cx++){
            col=getpixel(cv.x+cx,cv.y+cy);
            fputc((unsigned char)col,f);
        }
    fclose(f);
}

int fileLoad(const char *fn,Canvas &cv)
{
    FILE *f; int cx,cy,fw,fh;
    unsigned char b;
    f=fopen(fn,"rb"); if(!f) return 0;
    if(fgetc(f)!='B'||fgetc(f)!='G'||fgetc(f)!='P')
        {fclose(f);return 0;}
    fw=((unsigned char)fgetc(f))<<8; fw|=(unsigned char)fgetc(f);
    fh=((unsigned char)fgetc(f))<<8; fh|=(unsigned char)fgetc(f);
    for(cy=0;cy<cv.h&&cy<fh;cy++)
        for(cx=0;cx<cv.w&&cx<fw;cx++){
            b=(unsigned char)fgetc(f);
            putpixel(cv.x+cx,cv.y+cy,b&0x0F);
        }
    fclose(f);
    return 1;
}

/* ==================================================
   DIALOGS
   ================================================== */
void dlgFrame(int dx,int dy,int dw,int dh,const char *ttl)
{
    setfillstyle(SOLID_FILL,C_FACE); bar(dx,dy,dx+dw,dy+dh);
    raise3D(dx,dy,dx+dw,dy+dh);
    setfillstyle(SOLID_FILL,C_TITLEBAR);
    bar(dx+2,dy+2,dx+dw-2,dy+16);
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,CENTER_TEXT);
    setcolor(C_TITLETEXT);
    outtextxy(dx+6,dy+9,ttl);
}

void inputDialog(Mouse &ms,const char *prompt,char *buf,int maxlen)
{
    int  dx=155,dy=170,dw=310,dh=95,i,ch;
    unsigned int bsz;
    void *bg;

    bsz=(unsigned int)imagesize(dx,dy,dx+dw+4,dy+dh+4);
    bg=malloc(bsz);
    if(bg) getimage(dx,dy,dx+dw+4,dy+dh+4,bg);

    ms.hide();
    dlgFrame(dx,dy,dw,dh,"Filename");
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(LEFT_TEXT,TOP_TEXT);
    setcolor(C_BLACK);
    outtextxy(dx+8,dy+22,prompt);
    setfillstyle(SOLID_FILL,C_WHITE);
    bar(dx+8,dy+38,dx+dw-8,dy+54);
    sink3D(dx+8,dy+38,dx+dw-8,dy+54);
    drawBtn(dx+dw/2-60,dy+68,54,16,"OK",0);
    drawBtn(dx+dw/2+8, dy+68,60,16,"Cancel",0);
    ms.show();
    i=strlen(buf);

    for(;;){
        ms.hide();
        setfillstyle(SOLID_FILL,C_WHITE);
        bar(dx+10,dy+40,dx+dw-10,dy+52);
        settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
        settextjustify(LEFT_TEXT,CENTER_TEXT);
        setcolor(C_BLACK);
        outtextxy(dx+12,dy+46,buf);
        ms.show();
        if(kbhit()){
            ch=getch();
            if(ch==13) break;
            if(ch==27){buf[0]=0;break;}
            if(ch==8){if(i>0){i--;buf[i]=0;}}
            else if(ch==0||ch==0xE0){getch();}
            else if(ch>=32&&i<maxlen-1){buf[i++]=(char)ch;buf[i]=0;}
        } else {
            ms.poll();
            if(ms.clicked()){
                if(hitR(ms.x,ms.y,dx+dw/2-60,dy+68,54,16)) break;
                if(hitR(ms.x,ms.y,dx+dw/2+8, dy+68,60,16)){buf[0]=0;break;}
            }
        }
    }
    ms.hide();
    if(bg){putimage(dx,dy,bg,COPY_PUT);free(bg);}
    ms.show();
}

void msgDialog(Mouse &ms,const char *l1,const char *l2)
{
    int  dx=185,dy=185,dw=255,dh=85;
    unsigned int bsz;
    void *bg;

    bsz=(unsigned int)imagesize(dx,dy,dx+dw+4,dy+dh+4);
    bg=malloc(bsz);
    if(bg) getimage(dx,dy,dx+dw+4,dy+dh+4,bg);

    ms.hide();
    dlgFrame(dx,dy,dw,dh,"BGIPaint");
    settextstyle(DEFAULT_FONT,HORIZ_DIR,1);
    settextjustify(CENTER_TEXT,CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(dx+dw/2,dy+32,l1);
    outtextxy(dx+dw/2,dy+46,l2);
    drawBtn(dx+dw/2-22,dy+64,44,15,"OK",0);
    ms.show();
    for(;;){
        ms.poll();
        if(ms.clicked()&&hitR(ms.x,ms.y,dx+dw/2-22,dy+64,44,15)) break;
        if(kbhit()){getch();break;}
    }
    ms.hide();
    if(bg){putimage(dx,dy,bg,COPY_PUT);free(bg);}
    ms.show();
}

/* ==================================================
   CURSOR UPDATE LOGIC
   Call each frame to switch cursor based on position/tool
   ================================================== */
void updateCursor(Mouse &ms,int tool,int inCanvas)
{
    int newCur;
    if(!inCanvas){
        newCur=CUR_ARROW;
    } else if(tool==TOOL_ERASER){
        newCur=CUR_ERASER;
    } else if(tool==TOOL_PENCIL){
        newCur=CUR_PENCIL;
    } else {
        newCur=CUR_CROSS;
    }
    ms.setCursorShape(newCur);
}

/* ==================================================
   MAIN
   ================================================== */
int main(void)
{
    int gdriver=DETECT,gmode;
    int ch,which,item,col,tool,sz;
    int omx,omy,hItem,inCv;

    initgraph(&gdriver,&gmode,"C:\\TCC\\BGI");
    if(graphresult()!=grOk){
        printf("Graphics error - check C:\\TCC\\BGI\n");
        return 1;
    }

    Mouse        mouse;
    AppWindow    app("BGIPaint");
    MenuBar      menu;
    Toolbar      toolbar;
    ColorPalette palette;
    Canvas       canvas;

    app.ok_mouse=mouse.ok;

    /* ---- Layout ---- */
    int menuY = winY+TITLEBAR_H;
    int tbX   = winX+2;
    int tbY   = menuY+MENUBAR_H+2;
    int tbH   = WIN_H-TITLEBAR_H-MENUBAR_H-PALETTE_H-STATUS_H-6;
    int palY  = winY+WIN_H-PALETTE_H-STATUS_H-2;
    int canX  = tbX+TOOLBAR_W+4;
    int canY  = tbY;
    int canW  = WIN_W-TOOLBAR_W-10;
    int canH  = tbH;

    menu.setBarY(menuY);
    toolbar.setPos(tbX,tbY,TOOLBAR_W,tbH);
    palette.setPos(winX+2,palY,WIN_W-4,PALETTE_H);
    canvas.setPos(canX,canY,canW,canH);

    /* ---- Initial draw ---- */
    mouse.show();   /* normalize hide counter */
    setCursor(CUR_ARROW);
    mouse.poll();
    mouse.hide();
    app.drawShell(); menu.draw(); toolbar.draw(); palette.draw();
    canvas.clear(WHITE); canvas.drawBorder();
    app.drawStatus(0,0,0,canX,canY,canvas.showGrid,toolbar.brushSize);
    mouse.show();

    omx=mouse.x; omy=mouse.y; hItem=-1; inCv=0;

    /* ====================================================
       MAIN LOOP
       ==================================================== */
    while(app.running){
        mouse.poll();

        /* Recompute layout */
        menuY=winY+TITLEBAR_H;
        tbY  =menuY+MENUBAR_H+2;
        palY =winY+WIN_H-PALETTE_H-STATUS_H-2;
        canX =winX+2+TOOLBAR_W+4;
        canY =tbY;
        menu.setBarY(menuY);
        toolbar.setPos(winX+2,tbY,TOOLBAR_W,tbH);
        palette.setPos(winX+2,palY,WIN_W-4,PALETTE_H);
        canvas.setPos(canX,canY,canW,canH);

        /* ---- DRAG ---- */
        if(app.dragging){
            if(app.updateDrag(mouse.x,mouse.y,mouse.lb)){
                mouse.hide();
                app.fullRedraw(menu,toolbar,palette,canvas);
                canvas.drawGrid();
                mouse.show();
            }
            continue;
        }

        inCv=canvas.inCanvas(mouse.x,mouse.y);

        /* ---- CURSOR SHAPE ---- */
        if(menu.activeMenu==MENU_NONE)
            updateCursor(mouse,toolbar.curTool,inCv);

        /* ---- CANVAS DRAW ---- */
        if(canvas.drawing&&(mouse.x!=omx||mouse.y!=omy)){
            mouse.hide();
            canvas.mouseMove(mouse.x,mouse.y,
                             toolbar.curTool,palette.fg,palette.bg,
                             toolbar.brushSize);
            mouse.show();
        }

        /* ---- STATUS BAR ---- */
        if(mouse.x!=omx||mouse.y!=omy){
            mouse.hide();
            app.drawStatus(mouse.x,mouse.y,inCv,canX,canY,
                           canvas.showGrid,toolbar.brushSize);
            mouse.show();
            omx=mouse.x; omy=mouse.y;
        }

        /* ---- DROPDOWN HOVER ---- */
        if(menu.activeMenu!=MENU_NONE){
            int nh=-1;
            if(menu.hitItem(mouse.x,mouse.y,menu.activeMenu,&nh)){
                if(nh!=hItem){
                    mouse.hide();
                    if(hItem>=0) menu.drawItemHL(menu.activeMenu,hItem,0);
                    menu.drawItemHL(menu.activeMenu,nh,1);
                    mouse.show();
                    hItem=nh;
                }
            } else if(hItem>=0){
                mouse.hide();
                menu.drawItemHL(menu.activeMenu,hItem,0);
                mouse.show();
                hItem=-1;
            }
        } else hItem=-1;

        /* ---- MOUSE RELEASED ---- */
        if(mouse.released()&&canvas.drawing){
            mouse.hide();
            canvas.mouseUp(mouse.x,mouse.y,
                           toolbar.curTool,palette.fg,palette.bg,
                           toolbar.brushSize);
            if(canvas.showGrid) canvas.drawGrid();
            mouse.show();
        }

        /* ---- KEYBOARD ---- */
        if(kbhit()){
            ch=getch();
            if(ch==0||ch==0xE0) ch=getch();
            else if(ch==27){
                if(menu.activeMenu!=MENU_NONE){
                    mouse.hide();
                    menu.activeMenu=MENU_NONE;hItem=-1;menu.draw();
                    mouse.show();
                } else app.running=0;
            } else if(ch=='g'||ch=='G'){
                canvas.showGrid=!canvas.showGrid;
                mouse.hide();
                if(canvas.showGrid) canvas.drawGrid();
                else {
                    /* Redraw canvas area to erase grid lines */
                    app.fullRedraw(menu,toolbar,palette,canvas);
                }
                app.drawStatus(mouse.x,mouse.y,inCv,canX,canY,
                               canvas.showGrid,toolbar.brushSize);
                mouse.show();
            }
        }

        /* ---- RIGHT CLICK = BG COLOR ---- */
        if(mouse.rightClicked()&&palette.hitSwatch(mouse.x,mouse.y,&col)){
            mouse.hide(); palette.bg=col; palette.draw(); mouse.show();
        }

        /* ---- LEFT CLICK ---- */
        if(!mouse.clicked()) continue;

        /* Close */
        if(app.hitClose(mouse.x,mouse.y)){
            mouse.hide();
            drawBtn(app.closeBtnX(),app.closeBtnY(),16,TITLEBAR_H-4,"X",1);
            mouse.show(); delay(120); app.running=0;

        /* Title bar drag */
        } else if(app.hitTitle(mouse.x,mouse.y)){
            if(menu.activeMenu!=MENU_NONE){
                mouse.hide();
                menu.activeMenu=MENU_NONE;hItem=-1;menu.draw();
                mouse.show();
            } else app.startDrag(mouse.x,mouse.y);

        /* Menu title */
        } else if(menu.hitTitle(mouse.x,mouse.y,&which)){
            mouse.hide();
            if(menu.activeMenu==which){
                menu.activeMenu=MENU_NONE;hItem=-1;menu.draw();
            } else {
                menu.activeMenu=which;hItem=-1;
                menu.draw();menu.drawDrop(which);
            }
            mouse.show();

        /* Dropdown item */
        } else if(menu.activeMenu!=MENU_NONE&&
                  menu.hitItem(mouse.x,mouse.y,menu.activeMenu,&item)){
            int m=menu.activeMenu;
            mouse.hide();
            menu.activeMenu=MENU_NONE;hItem=-1;menu.draw();
            mouse.show();

            if(m==MENU_FILE){
                if(item==0){ /* New */
                    mouse.hide();
                    canvas.clear(WHITE); canvas.drawBorder();
                    strcpy(app.fname,"untitled.bgp");
                    app.drawTitle();
                    strcpy(app.status,"New canvas");
                    app.drawStatus(0,0,0,canX,canY,
                                   canvas.showGrid,toolbar.brushSize);
                    mouse.show();
                } else if(item==1){ /* Open */
                    char fn[80]; strcpy(fn,app.fname);
                    inputDialog(mouse,"Open filename:",fn,79);
                    if(fn[0]){
                        mouse.hide();
                        if(fileLoad(fn,canvas)){
                            strcpy(app.fname,fn);
                            strcpy(app.status,"File loaded");
                        } else strcpy(app.status,"File not found!");
                        app.fullRedraw(menu,toolbar,palette,canvas);
                        if(canvas.showGrid) canvas.drawGrid();
                        mouse.show();
                    }
                } else if(item==2){ /* Save */
                    fileSave(app.fname,canvas);
                    strcpy(app.status,"Saved: ");
                    strcat(app.status,app.fname);
                    mouse.hide();
                    app.drawStatus(0,0,0,canX,canY,
                                   canvas.showGrid,toolbar.brushSize);
                    mouse.show();
                } else if(item==3){ /* Save As */
                    char fn[80]; strcpy(fn,app.fname);
                    inputDialog(mouse,"Save as filename:",fn,79);
                    if(fn[0]){
                        fileSave(fn,canvas);
                        strcpy(app.fname,fn);
                        strcpy(app.status,"File saved");
                        mouse.hide();
                        app.drawTitle();
                        app.drawStatus(0,0,0,canX,canY,
                                       canvas.showGrid,toolbar.brushSize);
                        mouse.show();
                    }
                } else if(item==4) app.running=0;

            } else if(m==MENU_EDIT){
                if(item==0){ /* Clear */
                    mouse.hide();
                    canvas.clear(palette.bg);
                    canvas.drawBorder();
                    if(canvas.showGrid) canvas.drawGrid();
                    strcpy(app.status,"Canvas cleared");
                    app.drawStatus(0,0,0,canX,canY,
                                   canvas.showGrid,toolbar.brushSize);
                    mouse.show();
                }
            } else if(m==MENU_HELP){
                if(item==0)
                    msgDialog(mouse,"BGIPaint v3.4.2",
                              "Turbo C++ BGI  1995-2026");
            }

        /* Close dropdown on outside click */
        } else if(menu.activeMenu!=MENU_NONE){
            mouse.hide();
            menu.activeMenu=MENU_NONE;hItem=-1;menu.draw();
            mouse.show();

        /* Toolbar tool */
        } else if(toolbar.hitTool(mouse.x,mouse.y,&tool)){
            mouse.hide();
            toolbar.curTool=tool; toolbar.draw();
            mouse.show();

        /* Brush size */
        } else if(toolbar.hitBrush(mouse.x,mouse.y,&sz)){
            mouse.hide();
            toolbar.brushSize=sz; toolbar.draw();
            mouse.show();

        /* Palette left=FG */
        } else if(palette.hitSwatch(mouse.x,mouse.y,&col)){
            mouse.hide(); palette.fg=col; palette.draw(); mouse.show();

        /* Canvas click = start draw */
        } else if(canvas.inCanvas(mouse.x,mouse.y)){
            mouse.hide();
            canvas.mouseDown(mouse.x,mouse.y,
                             toolbar.curTool,palette.fg,palette.bg,
                             toolbar.brushSize);
            mouse.show();
        }

    } /* end while */

    /* Restore default cursor before exit */
    mouse.hide();
    setCursor(CUR_ARROW);
    closegraph();
    return 0;
}
