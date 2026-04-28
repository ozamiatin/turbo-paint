/*
 * TIC TAC TOE - Turbo C++ BGI Graphics
 * Win95 style + Mouse + AI + Score + Draggable + Close
 * Compile: Turbo C++ 3.0 / Borland C++ 3.1  VGA 640x480
 * Pure 7-bit ASCII - safe for DOS editors
 *
 * CLASS DESIGN:
 *
 *   Mouse        - INT 33h wrapper: poll, show, hide, click detect
 *
 *   GameWindow   - All Win95 drawing and window management:
 *                    position (x,y), drag state, close flag,
 *                    draw primitives (raise3D, sink3D, button),
 *                    title bar, board cells, score panel,
 *                    status bar, hover highlight, win line.
 *                    Owns layout via inline methods (boardX() etc.)
 *
 *   TicTacToe    - Game logic and AI:
 *                    board[3][3], scores, current player, game over,
 *                    minimax AI, placePiece(), resetGame().
 *                    Holds a reference to GameWindow for drawing.
 *
 *   main()       - Initialises BGI + objects, runs the event loop.
 */

#include <graphics.h>
#include <stdlib.h>
#include <stdio.h>
#include <conio.h>
#include <dos.h>
#include <string.h>

/* ---- EGA color aliases ---- */
#define C_DESKTOP    CYAN
#define C_FACE       LIGHTGRAY
#define C_HILIGHT    WHITE
#define C_SHADOW     DARKGRAY
#define C_DKSHADOW   BLACK
#define C_WHITE      WHITE
#define C_HOVER      LIGHTBLUE
#define C_TITLEBAR   BLUE
#define C_TITLEBAR2  LIGHTBLUE
#define C_TITLETEXT  WHITE
#define C_BLACK      BLACK
#define C_RED        RED
#define C_NAVY_O     BLUE
#define C_YELLOW     YELLOW

/* ---- Fixed dimensions ---- */
#define WIN_W        540
#define WIN_H        440
#define TITLEBAR_H   22
#define CELL_W       166
#define CELL_H       100
#define BOARD_W      (CELL_W * 3)
#define BOARD_H      (CELL_H * 3)
#define DRAG_THR     3       /* pixels before drag redraws */

/* ==================================================
   CLASS: Mouse
   Wraps INT 33h mouse driver.
   ================================================== */
class Mouse {
public:
    int ok;         /* 1 if driver found */
    int x, y;      /* current position  */
    int lb;        /* left button now   */
    int lastLb;    /* left button prev  */

    Mouse();
    void show();
    void hide();
    void poll();
    int  clicked()  { return ( lb && !lastLb); }
    int  released() { return (!lb &&  lastLb); }

private:
    void call(int func);
};

Mouse::Mouse()
{
    union REGS r;
    r.x.ax = 0;
    int86(0x33, &r, &r);
    ok     = (r.x.ax == 0xFFFF) ? 1 : 0;
    x = y  = 0;
    lb     = 0;
    lastLb = 0;
}

void Mouse::show()
{
    union REGS r;
    if (!ok) return;
    r.x.ax = 1; int86(0x33, &r, &r);
}

void Mouse::hide()
{
    union REGS r;
    if (!ok) return;
    r.x.ax = 2; int86(0x33, &r, &r);
}

void Mouse::poll()
{
    union REGS r;
    if (!ok) { lb = 0; return; }
    r.x.ax = 3;
    int86(0x33, &r, &r);
    x      = r.x.cx;
    y      = r.x.dx;
    lastLb = lb;
    lb     = (r.x.bx & 1) ? 1 : 0;
}

/* ==================================================
   CLASS: GameWindow
   Owns window position, drag, close, and all drawing.
   ================================================== */
class GameWindow {
public:
    int  x, y;          /* top-left of window */
    int  running;       /* 0 = close requested */
    int  aiMode;        /* 1 = vs AI */
    int  ok_mouse;      /* set from Mouse.ok after init */
    char statusMsg[80];

    /* Drag state */
    int  dragging;
    int  dragOffX, dragOffY;
    int  dragLastX, dragLastY;

    /* Hover state */
    int  hoverRow, hoverCol, hoverActive;

    GameWindow(int startX, int startY);

    /* Layout accessors (computed from x,y) */
    int boardX()    { return x + 20; }
    int boardY()    { return y + TITLEBAR_H + 62; }
    int statusY()   { return y + WIN_H - 30; }
    int btn1X()     { return x + 20; }
    int btn2X()     { return x + 148; }
    int btnY()      { return y + TITLEBAR_H + 10; }
    int scoreX()    { return x + WIN_W - 160; }
    int scoreY()    { return y + TITLEBAR_H + 6; }
    int closeBtnX() { return x + WIN_W - 20; }
    int closeBtnY() { return y + 3; }

    /* Drawing */
    void raise3D(int x1, int y1, int x2, int y2);
    void sink3D (int x1, int y1, int x2, int y2);
    void drawButton(int bx, int by, int bw, int bh,
                    char *label, int pressed);
    void drawTitleBar();
    void drawShell();
    void drawBoard(int board[3][3]);
    void drawPieceX(int row, int col);
    void drawPieceO(int row, int col);
    void drawAllPieces(int board[3][3]);
    void drawHover(int row, int col, int on);
    void drawScore(int sx, int so, int sd);
    void drawStatus();
    void drawWinLine(int r1, int c1, int r2, int c2);
    void fullRedraw(int board[3][3], int sx, int so, int sd);

    /* Hit testing */
    int hitRect(int mx, int my, int rx, int ry, int rw, int rh);
    int hitCell(int mx, int my, int *r, int *c);
    int hitTitleBar(int mx, int my);
    int hitCloseBtn(int mx, int my);
    int hitBtn1(int mx, int my);
    int hitBtn2(int mx, int my);

    /* Drag */
    void startDrag(int mx, int my);
    int  updateDrag(int mx, int my, int lb);  /* returns 1 if moved */
    void clamp();
};

GameWindow::GameWindow(int startX, int startY)
{
    x          = startX;
    y          = startY;
    running    = 1;
    aiMode     = 1;
    ok_mouse   = 0;
    dragging   = 0;
    hoverRow   = -1;
    hoverCol   = -1;
    hoverActive= 0;
    strcpy(statusMsg, "Your turn  (You=X  AI=O)");
}

/* ---- 3D primitives ---- */
void GameWindow::raise3D(int x1, int y1, int x2, int y2)
{
    setcolor(C_HILIGHT);
    line(x1,   y1,   x2-1, y1);
    line(x1,   y1,   x1,   y2-1);
    setcolor(C_DKSHADOW);
    line(x2,   y1,   x2,   y2);
    line(x1,   y2,   x2,   y2);
    setcolor(C_FACE);
    line(x1+1, y1+1, x2-2, y1+1);
    line(x1+1, y1+1, x1+1, y2-2);
    setcolor(C_SHADOW);
    line(x2-1, y1+1, x2-1, y2-1);
    line(x1+1, y2-1, x2-1, y2-1);
}

void GameWindow::sink3D(int x1, int y1, int x2, int y2)
{
    setcolor(C_SHADOW);
    line(x1,   y1,   x2-1, y1);
    line(x1,   y1,   x1,   y2-1);
    setcolor(C_HILIGHT);
    line(x2,   y1,   x2,   y2);
    line(x1,   y2,   x2,   y2);
    setcolor(C_DKSHADOW);
    line(x1+1, y1+1, x2-2, y1+1);
    line(x1+1, y1+1, x1+1, y2-2);
    setcolor(C_FACE);
    line(x2-1, y1+1, x2-1, y2-1);
    line(x1+1, y2-1, x2-1, y2-1);
}

void GameWindow::drawButton(int bx, int by, int bw, int bh,
                             char *label, int pressed)
{
    setfillstyle(SOLID_FILL, C_FACE);
    bar(bx+1, by+1, bx+bw-1, by+bh-1);
    if (pressed) sink3D(bx, by, bx+bw, by+bh);
    else         raise3D(bx, by, bx+bw, by+bh);
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(bx + bw/2, by + bh/2, label);
}

/* ---- Title bar ---- */
void GameWindow::drawTitleBar()
{
    int tx   = x + 2;
    int ty   = y + 2;
    int tw   = WIN_W - 24;
    int th   = TITLEBAR_H - 2;
    int half = tw / 2;

    setfillstyle(SOLID_FILL, C_TITLEBAR);
    bar(tx, ty, tx + half, ty + th);

    setfillstyle(SOLID_FILL, C_TITLEBAR2);
    bar(tx + half + 1, ty, tx + tw, ty + th);

    setfillstyle(SOLID_FILL, C_DKSHADOW);
    bar(tx+2, ty+3, tx+14, ty+th-3);
    raise3D(tx+2, ty+3, tx+14, ty+th-3);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_TITLETEXT);
    outtextxy(tx+20, ty+th/2, "Tic Tac Toe");

    drawButton(closeBtnX(), closeBtnY(), 16, TITLEBAR_H-4, "X", 0);
}

/* ---- Window shell (desktop + frame) ---- */
void GameWindow::drawShell()
{
    setfillstyle(SOLID_FILL, C_DESKTOP);
    bar(0, 0, 639, 479);

    setfillstyle(SOLID_FILL, C_FACE);
    bar(x, y, x+WIN_W, y+WIN_H);

    raise3D(x, y, x+WIN_W, y+WIN_H);
    drawTitleBar();
}

/* ---- Board cells ---- */
void GameWindow::drawBoard(int board[3][3])
{
    int r, c, cx, cy;

    sink3D(boardX()-4, boardY()-4,
           boardX()+BOARD_W+4, boardY()+BOARD_H+4);

    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            cx = boardX() + c * CELL_W;
            cy = boardY() + r * CELL_H;
            setfillstyle(SOLID_FILL, C_WHITE);
            bar(cx+3, cy+3, cx+CELL_W-3, cy+CELL_H-3);
            sink3D(cx, cy, cx+CELL_W, cy+CELL_H);
        }
    }
}

/* ---- Piece drawing ---- */
void GameWindow::drawPieceX(int row, int col)
{
    int mg = 20;
    int x1 = boardX() + col*CELL_W + mg;
    int y1 = boardY() + row*CELL_H + mg;
    int x2 = boardX() + col*CELL_W + CELL_W - mg;
    int y2 = boardY() + row*CELL_H + CELL_H - mg;
    int i;
    setcolor(C_RED);
    for (i = -3; i <= 3; i++) {
        line(x1+i, y1, x2+i, y2);
        line(x1+i, y2, x2+i, y1);
    }
}

void GameWindow::drawPieceO(int row, int col)
{
    int mg = 14;
    int cx = boardX() + col*CELL_W + CELL_W/2;
    int cy = boardY() + row*CELL_H + CELL_H/2;
    int rx = CELL_W/2 - mg;
    int ry = CELL_H/2 - mg;
    int i;
    setcolor(C_NAVY_O);
    for (i = -3; i <= 3; i++)
        ellipse(cx, cy, 0, 360, rx+i, ry+i);
}

void GameWindow::drawAllPieces(int board[3][3])
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++) {
            if      (board[r][c] == 1) drawPieceX(r, c);
            else if (board[r][c] == 2) drawPieceO(r, c);
        }
}

void GameWindow::drawHover(int row, int col, int on)
{
    int hx  = boardX() + col*CELL_W + 3;
    int hy  = boardY() + row*CELL_H + 3;
    int hx2 = hx + CELL_W - 6;
    int hy2 = hy + CELL_H - 6;
    setcolor(on ? C_HOVER : C_WHITE);
    rectangle(hx,   hy,   hx2,   hy2);
    rectangle(hx+1, hy+1, hx2-1, hy2-1);
}

/* ---- Score panel ---- */
void GameWindow::drawScore(int sx, int so, int sd)
{
    char buf[40];
    int  pw = 145, ph = 30;
    int  px = scoreX(), py = scoreY();

    setfillstyle(SOLID_FILL, C_FACE);
    bar(px-2, py-2, px+pw+2, py+ph+2);
    sink3D(px, py, px+pw, py+ph);
    setfillstyle(SOLID_FILL, C_WHITE);
    bar(px+2, py+2, px+pw-2, py+ph-2);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    setcolor(C_BLACK);
    sprintf(buf, "X:%d  O:%d  D:%d", sx, so, sd);
    outtextxy(px+5, py+5, buf);
    outtextxy(px+5, py+17, (aiMode ? "Mode: vs AI" : "Mode: 2P   "));
}

/* ---- Status bar ---- */
void GameWindow::drawStatus()
{
    int sx = x + 8;
    int sy = statusY();
    int sw = WIN_W - 16;
    int sh = 22;

    setfillstyle(SOLID_FILL, C_FACE);
    bar(x+2, sy-4, x+WIN_W-2, y+WIN_H-2);
    setfillstyle(SOLID_FILL, C_WHITE);
    bar(sx+2, sy+2, sx+sw-2, sy+sh-2);
    sink3D(sx, sy, sx+sw, sy+sh);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(sx+6, sy+sh/2, statusMsg);
}

/* ---- Win line flash ---- */
void GameWindow::drawWinLine(int r1, int c1, int r2, int c2)
{
    int lx1 = boardX() + c1*CELL_W + CELL_W/2;
    int ly1 = boardY() + r1*CELL_H + CELL_H/2;
    int lx2 = boardX() + c2*CELL_W + CELL_W/2;
    int ly2 = boardY() + r2*CELL_H + CELL_H/2;
    int i, j, col;

    for (j = 0; j < 5; j++) {
        col = (j % 2 == 0) ? C_YELLOW : C_WHITE;
        setcolor(col);
        for (i = -3; i <= 3; i++) {
            if      (lx1 == lx2) line(lx1+i, ly1, lx2+i, ly2);
            else if (ly1 == ly2) line(lx1, ly1+i, lx2, ly2+i);
            else { line(lx1+i, ly1, lx2+i, ly2);
                   line(lx1, ly1+i, lx2, ly2+i); }
        }
        delay(150);
    }
    setcolor(C_YELLOW);
    for (i = -3; i <= 3; i++) {
        if      (lx1 == lx2) line(lx1+i, ly1, lx2+i, ly2);
        else if (ly1 == ly2) line(lx1, ly1+i, lx2, ly2+i);
        else                 line(lx1+i, ly1, lx2+i, ly2);
    }
}

/* ---- Full redraw ---- */
void GameWindow::fullRedraw(int board[3][3], int sx, int so, int sd)
{
    /* Hide cursor during full repaint to avoid artifacts.
       fullRedraw is always called from outside, so the
       hide/show pair here is always balanced.            */
    union REGS r;
    if (ok_mouse) { r.x.ax = 2; int86(0x33, &r, &r); }

    drawShell();
    drawButton(btn1X(), btnY(), 115, 22, "vs Computer", aiMode==1);
    drawButton(btn2X(), btnY(), 115, 22, "2 Players",   aiMode==0);
    drawScore(sx, so, sd);
    drawBoard(board);
    drawAllPieces(board);
    drawStatus();

    if (ok_mouse) { r.x.ax = 1; int86(0x33, &r, &r); }
}

/* ---- Hit testing ---- */
int GameWindow::hitRect(int mx, int my,
                         int rx, int ry, int rw, int rh)
{
    return (mx >= rx && mx <= rx+rw && my >= ry && my <= ry+rh);
}

int GameWindow::hitCell(int mx, int my, int *r, int *c)
{
    int col, row;
    if (mx < boardX() || mx >= boardX()+BOARD_W) return 0;
    if (my < boardY() || my >= boardY()+BOARD_H) return 0;
    col = (mx - boardX()) / CELL_W;
    row = (my - boardY()) / CELL_H;
    if (col < 0 || col > 2 || row < 0 || row > 2) return 0;
    *r = row; *c = col;
    return 1;
}

int GameWindow::hitTitleBar(int mx, int my)
{
    if (!hitRect(mx, my, x, y, WIN_W, TITLEBAR_H)) return 0;
    if ( hitRect(mx, my, closeBtnX(), closeBtnY(), 16, TITLEBAR_H-4))
        return 0;
    return 1;
}

int GameWindow::hitCloseBtn(int mx, int my)
{
    return hitRect(mx, my, closeBtnX(), closeBtnY(), 16, TITLEBAR_H-4);
}

int GameWindow::hitBtn1(int mx, int my)
{
    return hitRect(mx, my, btn1X(), btnY(), 115, 22);
}

int GameWindow::hitBtn2(int mx, int my)
{
    return hitRect(mx, my, btn2X(), btnY(), 115, 22);
}

/* ---- Drag ---- */
void GameWindow::startDrag(int mx, int my)
{
    dragging  = 1;
    dragOffX  = mx - x;
    dragOffY  = my - y;
    dragLastX = x;
    dragLastY = y;
}

/* Returns 1 if window moved and needs redraw */
int GameWindow::updateDrag(int mx, int my, int lb)
{
    int nx, ny, dx, dy;
    if (!dragging) return 0;
    if (!lb) { dragging = 0; return 0; }

    nx = mx - dragOffX;
    ny = my - dragOffY;
    dx = nx - dragLastX; if (dx < 0) dx = -dx;
    dy = ny - dragLastY; if (dy < 0) dy = -dy;

    if (dx >= DRAG_THR || dy >= DRAG_THR) {
        x = nx; y = ny;
        clamp();
        dragLastX = x; dragLastY = y;
        hoverRow = -1; hoverCol = -1; hoverActive = 0;
        return 1;
    }
    return 0;
}

void GameWindow::clamp()
{
    if (x < 0)           x = 0;
    if (y < 0)           y = 0;
    if (x + WIN_W > 639) x = 639 - WIN_W;
    if (y + WIN_H > 479) y = 479 - WIN_H;
}

/* ==================================================
   CLASS: TicTacToe
   Game logic, AI, and piece interaction.
   Holds a reference to GameWindow for drawing.
   ================================================== */
class TicTacToe {
public:
    int board[3][3];
    int curRow, curCol;
    int currentPlayer;
    int gameOver;
    int winner;
    int scoreX, scoreO, scoreDraw;

    GameWindow *win;    /* pointer to window for drawing */

    TicTacToe(GameWindow *w);

    void reset();
    void placePiece();

private:
    int  checkWin(int p, int *r1, int *c1, int *r2, int *c2);
    int  checkWinSimple(int p);
    int  isBoardFull();
    int  minimax(int depth, int isMax);
    void aiMove();
};

TicTacToe::TicTacToe(GameWindow *w)
{
    win       = w;
    scoreX    = 0;
    scoreO    = 0;
    scoreDraw = 0;
    reset();
}

void TicTacToe::reset()
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            board[r][c] = 0;

    curRow = 1; curCol = 1;
    currentPlayer = 1;
    gameOver = 0; winner = 0;

    if (win->aiMode)
        strcpy(win->statusMsg, "Your turn  (You=X  AI=O)");
    else
        strcpy(win->statusMsg, "Player X's turn");
}

int TicTacToe::checkWin(int p,
                         int *r1, int *c1, int *r2, int *c2)
{
    int i;
    for (i = 0; i < 3; i++)
        if (board[i][0]==p && board[i][1]==p && board[i][2]==p)
            { *r1=i;*c1=0;*r2=i;*c2=2; return 1; }
    for (i = 0; i < 3; i++)
        if (board[0][i]==p && board[1][i]==p && board[2][i]==p)
            { *r1=0;*c1=i;*r2=2;*c2=i; return 1; }
    if (board[0][0]==p && board[1][1]==p && board[2][2]==p)
        { *r1=0;*c1=0;*r2=2;*c2=2; return 1; }
    if (board[0][2]==p && board[1][1]==p && board[2][0]==p)
        { *r1=0;*c1=2;*r2=2;*c2=0; return 1; }
    return 0;
}

int TicTacToe::checkWinSimple(int p)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (board[i][0]==p && board[i][1]==p && board[i][2]==p) return 1;
        if (board[0][i]==p && board[1][i]==p && board[2][i]==p) return 1;
    }
    if (board[0][0]==p && board[1][1]==p && board[2][2]==p) return 1;
    if (board[0][2]==p && board[1][1]==p && board[2][0]==p) return 1;
    return 0;
}

int TicTacToe::isBoardFull()
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            if (board[r][c] == 0) return 0;
    return 1;
}

int TicTacToe::minimax(int depth, int isMax)
{
    int r, c, best, val;
    if (checkWinSimple(2)) return  10 - depth;
    if (checkWinSimple(1)) return -10 + depth;
    if (isBoardFull())     return 0;

    if (isMax) {
        best = -100;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                if (board[r][c] == 0) {
                    board[r][c] = 2;
                    val = minimax(depth+1, 0);
                    board[r][c] = 0;
                    if (val > best) best = val;
                }
        return best;
    } else {
        best = 100;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                if (board[r][c] == 0) {
                    board[r][c] = 1;
                    val = minimax(depth+1, 1);
                    board[r][c] = 0;
                    if (val < best) best = val;
                }
        return best;
    }
}

void TicTacToe::aiMove()
{
    int r, c, val;
    int bestVal = -100;
    int bestR = -1, bestC = -1;

    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            if (board[r][c] == 0) {
                board[r][c] = 2;
                val = minimax(0, 0);
                board[r][c] = 0;
                if (val > bestVal) {
                    bestVal = val;
                    bestR = r; bestC = c;
                }
            }

    if (bestR >= 0) {
        board[bestR][bestC] = 2;
        win->drawPieceO(bestR, bestC);
    }
}

void TicTacToe::placePiece()
{
    int wr1, wc1, wr2, wc2;

    if (board[curRow][curCol] != 0) return;

    board[curRow][curCol] = currentPlayer;
    if (currentPlayer == 1) win->drawPieceX(curRow, curCol);
    else                    win->drawPieceO(curRow, curCol);

    if (checkWin(currentPlayer, &wr1, &wc1, &wr2, &wc2)) {
        gameOver = 1; winner = currentPlayer;
        win->drawWinLine(wr1, wc1, wr2, wc2);
        if (currentPlayer == 1) {
            scoreX++;
            strcpy(win->statusMsg, win->aiMode ?
                "You win!  Click or R to restart" :
                "X wins!   R to restart");
        } else {
            scoreO++;
            strcpy(win->statusMsg, win->aiMode ?
                "AI wins!  Click or R to restart" :
                "O wins!   R to restart");
        }
        win->drawScore(scoreX, scoreO, scoreDraw);
        win->drawStatus();
        return;
    }
    if (isBoardFull()) {
        gameOver = 1; winner = 0; scoreDraw++;
        strcpy(win->statusMsg, "Draw!  Click or R to restart");
        win->drawScore(scoreX, scoreO, scoreDraw);
        win->drawStatus();
        return;
    }

    currentPlayer = (currentPlayer == 1) ? 2 : 1;

    if (win->aiMode && currentPlayer == 2) {
        strcpy(win->statusMsg, "AI is thinking...");
        win->drawStatus();
        delay(250);
        aiMove();
        if (checkWin(2, &wr1, &wc1, &wr2, &wc2)) {
            gameOver = 1; winner = 2; scoreO++;
            win->drawWinLine(wr1, wc1, wr2, wc2);
            strcpy(win->statusMsg, "AI wins!  Click or R to restart");
        } else if (isBoardFull()) {
            gameOver = 1; winner = 0; scoreDraw++;
            strcpy(win->statusMsg, "Draw!  Click or R to restart");
        } else {
            currentPlayer = 1;
            strcpy(win->statusMsg, "Your turn");
        }
        win->drawScore(scoreX, scoreO, scoreDraw);
        win->drawStatus();
    } else {
        strcpy(win->statusMsg,
               (currentPlayer==1) ? "Player X's turn" : "Player O's turn");
        win->drawStatus();
    }
}

/* ==================================================
   MAIN  -  init, event loop, cleanup
   ================================================== */
int main(void)
{
    int gdriver = DETECT, gmode;
    int ch, oldRow, oldCol, newHR, newHC;

    initgraph(&gdriver, &gmode, "C:\\TC\\BGI");
    if (graphresult() != grOk) {
        printf("Graphics error - check BGI path.\n");
        return 1;
    }

    Mouse      mouse;
    GameWindow win(50, 20);
    TicTacToe  game(&win);

    win.ok_mouse = mouse.ok;  /* let window know if mouse driver is present */
    mouse.show();
    mouse.poll();   /* init lastLb before first draw */
    win.fullRedraw(game.board, game.scoreX, game.scoreO, game.scoreDraw);

    while (win.running) {
        mouse.poll();

        /* ==== DRAG ==== */
        if (win.dragging) {
            if (win.updateDrag(mouse.x, mouse.y, mouse.lb)) {
                win.fullRedraw(game.board,
                               game.scoreX, game.scoreO, game.scoreDraw);
            }
            continue;
        }

        /* ==== KEYBOARD ==== */
        if (kbhit()) {
            ch = getch();
            if (ch == 0 || ch == 0xE0) {
                ch = getch();
                if (ch == 72) ch = 'w';
                if (ch == 80) ch = 's';
                if (ch == 75) ch = 'a';
                if (ch == 77) ch = 'd';
            }
            if (ch == 27) break;

            if (ch == 'r' || ch == 'R') {
                game.reset();
                win.fullRedraw(game.board,
                               game.scoreX, game.scoreO, game.scoreDraw);
                win.hoverRow = -1; win.hoverCol = -1; win.hoverActive = 0;
                continue;
            }

            if (!game.gameOver) {
                oldRow = game.curRow; oldCol = game.curCol;
                if ((ch=='w'||ch=='W') && game.curRow > 0) game.curRow--;
                if ((ch=='s'||ch=='S') && game.curRow < 2) game.curRow++;
                if ((ch=='a'||ch=='A') && game.curCol > 0) game.curCol--;
                if ((ch=='d'||ch=='D') && game.curCol < 2) game.curCol++;

                if (game.curRow != oldRow || game.curCol != oldCol) {
                    mouse.hide();
                    win.drawHover(oldRow, oldCol, 0);
                    if      (game.board[oldRow][oldCol]==1)
                        win.drawPieceX(oldRow, oldCol);
                    else if (game.board[oldRow][oldCol]==2)
                        win.drawPieceO(oldRow, oldCol);
                    win.drawHover(game.curRow, game.curCol, 1);
                    mouse.show();
                }
                if (ch == 13 || ch == ' ') {
                    mouse.hide();
                    win.drawHover(game.curRow, game.curCol, 0);
                    mouse.show();
                    game.placePiece();
                }
            }
        }

        /* ==== MOUSE HOVER ==== */
        if (!game.gameOver &&
            win.hitCell(mouse.x, mouse.y, &newHR, &newHC)) {
            if (newHR != win.hoverRow || newHC != win.hoverCol) {
                mouse.hide();
                if (win.hoverActive) {
                    win.drawHover(win.hoverRow, win.hoverCol, 0);
                    if      (game.board[win.hoverRow][win.hoverCol]==1)
                        win.drawPieceX(win.hoverRow, win.hoverCol);
                    else if (game.board[win.hoverRow][win.hoverCol]==2)
                        win.drawPieceO(win.hoverRow, win.hoverCol);
                }
                win.hoverRow = newHR; win.hoverCol = newHC;
                win.hoverActive = 1;
                if (game.board[win.hoverRow][win.hoverCol] == 0)
                    win.drawHover(win.hoverRow, win.hoverCol, 1);
                mouse.show();
            }
        } else if (win.hoverActive) {
            mouse.hide();
            win.drawHover(win.hoverRow, win.hoverCol, 0);
            if      (game.board[win.hoverRow][win.hoverCol]==1)
                win.drawPieceX(win.hoverRow, win.hoverCol);
            else if (game.board[win.hoverRow][win.hoverCol]==2)
                win.drawPieceO(win.hoverRow, win.hoverCol);
            mouse.show();
            win.hoverRow = -1; win.hoverCol = -1; win.hoverActive = 0;
        }

        /* ==== MOUSE CLICK ==== */
        if (mouse.clicked()) {

            /* Close button */
            if (win.hitCloseBtn(mouse.x, mouse.y)) {
                mouse.hide();
                win.drawButton(win.closeBtnX(), win.closeBtnY(),
                               16, TITLEBAR_H-4, "X", 1);
                mouse.show();
                delay(120);
                win.running = 0;

            /* Start drag */
            } else if (win.hitTitleBar(mouse.x, mouse.y)) {
                win.startDrag(mouse.x, mouse.y);

            /* Mode: vs Computer */
            } else if (win.hitBtn1(mouse.x, mouse.y)) {
                if (!win.aiMode) {
                    win.aiMode = 1;
                    game.reset();
                    win.fullRedraw(game.board,
                                   game.scoreX, game.scoreO, game.scoreDraw);
                    win.hoverRow=-1; win.hoverCol=-1; win.hoverActive=0;
                }

            /* Mode: 2 Players */
            } else if (win.hitBtn2(mouse.x, mouse.y)) {
                if (win.aiMode) {
                    win.aiMode = 0;
                    game.reset();
                    win.fullRedraw(game.board,
                                   game.scoreX, game.scoreO, game.scoreDraw);
                    win.hoverRow=-1; win.hoverCol=-1; win.hoverActive=0;
                }

            /* Board cell */
            } else if (!game.gameOver) {
                if (win.hitCell(mouse.x, mouse.y,
                                &game.curRow, &game.curCol)) {
                    mouse.hide();
                    win.drawHover(game.curRow, game.curCol, 0);
                    mouse.show();
                    game.placePiece();
                    win.hoverRow=-1; win.hoverCol=-1; win.hoverActive=0;
                }

            /* Click after game over = restart */
            } else {
                game.reset();
                win.fullRedraw(game.board,
                               game.scoreX, game.scoreO, game.scoreDraw);
                win.hoverRow=-1; win.hoverCol=-1; win.hoverActive=0;
            }
        }
    }

    mouse.hide();
    closegraph();
    return 0;
}