/*
 * TIC TAC TOE - Turbo C++ BGI Graphics
 * Windows 95 color scheme + Mouse + AI (minimax)
 * Compile: Turbo C++ 3.0 / Borland C++ 3.1
 * Pure 7-bit ASCII - safe for DOS editors
 */

#include <graphics.h>
#include <stdlib.h>
#include <stdio.h>
#include <conio.h>
#include <dos.h>
#include <string.h>

/* ==================================================
   WIN95 PALETTE  (BGI palette indices 0-15)
   We remap the EGA palette to match Win95 grey tones.
   Index assignments we use:
     0  = Win95 desktop teal  (actual bg fill color)
     1  = Dark shadow  (dark grey border edge)
     2  = Mid grey     (button face)
     3  = Light face   (raised highlight)
     4  = Red X
     5  = Dark navy    (title bar text shadow)
     6  = Title bar blue (bright)
     7  = White text
     8  = Dark grey    (sunken shadow)
     9  = Window white
    10  = Green (O piece)
    11  = Bright yellow (win flash)
    12  = Bright red (X piece)
    13  = Title bar gradient dark
    14  = Title bar gradient light
    15  = White
   ================================================== */

/* BGI palette slots we use for Win95 look */
#define C_DESKTOP     2     /* teal green desktop */
#define C_BTN_FACE    7     /* light grey button face */
#define C_BTN_HILIGHT 15    /* white highlight edge */
#define C_BTN_SHADOW  8     /* dark shadow edge */
#define C_BTN_DKSHADOW 0    /* darkest outer shadow */
#define C_TITLEBAR    1     /* dark navy title bar */
#define C_TITLETEXT   15    /* white title bar text */
#define C_WINBG       7     /* window background (light grey) */
#define C_TEXT        0     /* black window text */
#define C_X_PIECE     4     /* red X */
#define C_O_PIECE     1     /* navy O */
#define C_WIN_FLASH   14    /* yellow win line */
#define C_STATUSBG    7     /* status area */
#define C_HOVER       9     /* cell hover cyan tint */

/* ==================================================
   LAYOUT
   ================================================== */
#define WIN_X        60     /* outer window left */
#define WIN_Y        30     /* outer window top  */
#define WIN_W        520
#define WIN_H        420

#define TITLEBAR_H   24

#define BOARD_X      (WIN_X + 20)
#define BOARD_Y      (WIN_Y + TITLEBAR_H + 50)
#define CELL_W       150
#define CELL_H       100
#define BOARD_W      (CELL_W * 3)
#define BOARD_H      (CELL_H * 3)

#define STATUS_Y     (WIN_Y + WIN_H - 36)

/* Button (mode select) */
#define BTN_W        110
#define BTN_H        22
#define BTN1_X       (WIN_X + 30)
#define BTN2_X       (WIN_X + 160)
#define BTN_Y        (WIN_Y + TITLEBAR_H + 14)

/* ==================================================
   GLOBALS
   ================================================== */
int board[3][3];      /* 0=empty 1=X(human) 2=O(AI/P2) */
int curRow, curCol;
int currentPlayer;
int gameOver;
int winner;
char statusMsg[80];
int aiMode;           /* 1 = vs AI, 0 = 2 player */

/* Mouse state */
int  mouseOK;
int  mouseX, mouseY;
int  mouseLB;         /* left button pressed this tick */
int  lastLB;          /* previous tick button state */

/* ==================================================
   MOUSE via INT 33h
   ================================================== */
void mouseReset(void)
{
    union REGS r;
    r.x.ax = 0;
    int86(0x33, &r, &r);
    mouseOK = (r.x.ax == 0xFFFF) ? 1 : 0;
}

void mouseShow(void)
{
    union REGS r;
    if (!mouseOK) return;
    r.x.ax = 1;
    int86(0x33, &r, &r);
}

void mouseHide(void)
{
    union REGS r;
    if (!mouseOK) return;
    r.x.ax = 2;
    int86(0x33, &r, &r);
}

void mousePoll(void)
{
    union REGS r;
    if (!mouseOK) { mouseLB = 0; return; }
    r.x.ax = 3;
    int86(0x33, &r, &r);
    /* In 640x480 graphics the driver reports 0..639 / 0..479 */
    mouseX  = r.x.cx;
    mouseY  = r.x.dx;
    lastLB  = mouseLB;
    mouseLB = (r.x.bx & 1) ? 1 : 0;
}

/* Returns 1 on a fresh left-click (released -> pressed) */
int mouseClicked(void)
{
    return (mouseLB && !lastLB);
}

/* ==================================================
   WIN95 DRAWING PRIMITIVES
   ================================================== */

/* 3-D raised rectangle (Win95 button up) */
void raise3D(int x1, int y1, int x2, int y2)
{
    /* Outer light */
    setcolor(C_BTN_HILIGHT);
    line(x1, y1, x2-1, y1);
    line(x1, y1, x1, y2-1);
    /* Outer dark */
    setcolor(C_BTN_DKSHADOW);
    line(x2, y1, x2, y2);
    line(x1, y2, x2, y2);
    /* Inner light */
    setcolor(C_BTN_FACE);
    line(x1+1, y1+1, x2-2, y1+1);
    line(x1+1, y1+1, x1+1, y2-2);
    /* Inner dark */
    setcolor(C_BTN_SHADOW);
    line(x2-1, y1+1, x2-1, y2-1);
    line(x1+1, y2-1, x2-1, y2-1);
}

/* 3-D sunken rectangle (pressed / cell inset) */
void sink3D(int x1, int y1, int x2, int y2)
{
    /* Outer dark */
    setcolor(C_BTN_SHADOW);
    line(x1, y1, x2-1, y1);
    line(x1, y1, x1, y2-1);
    /* Outer light */
    setcolor(C_BTN_HILIGHT);
    line(x2, y1, x2, y2);
    line(x1, y2, x2, y2);
    /* Inner darkest */
    setcolor(C_BTN_DKSHADOW);
    line(x1+1, y1+1, x2-2, y1+1);
    line(x1+1, y1+1, x1+1, y2-2);
    /* Inner face */
    setcolor(C_BTN_FACE);
    line(x2-1, y1+1, x2-1, y2-1);
    line(x1+1, y2-1, x2-1, y2-1);
}

/* Filled button with 3-D border */
void drawButton(int x, int y, int w, int h, char *label, int pressed)
{
    /* Face fill */
    setfillstyle(SOLID_FILL, C_BTN_FACE);
    bar(x+1, y+1, x+w-1, y+h-1);
    if (pressed)
        sink3D(x, y, x+w, y+h);
    else
        raise3D(x, y, x+w, y+h);
    /* Label */
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setcolor(C_TEXT);
    outtextxy(x + w/2, y + h/2, label);
}

/* Title bar */
void drawTitleBar(void)
{
    int i, shade;
    int tx = WIN_X + 2;
    int ty = WIN_Y + 2;
    int tw = WIN_W - 4;

    /* Gradient: dark navy -> bright blue, left to right */
    for (i = 0; i < tw; i++) {
        shade = (i < tw/2) ? C_BTN_DKSHADOW : C_TITLEBAR;
        setcolor(shade);
        line(tx+i, ty, tx+i, ty + TITLEBAR_H - 2);
    }
    /* Title text */
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_TITLETEXT);
    outtextxy(tx + 6, ty + TITLEBAR_H/2, "Tic Tac Toe");

    /* Close button [X] */
    drawButton(WIN_X + WIN_W - 20, WIN_Y + 4, 16, 14, "X", 0);
}

/* Outer window frame */
void drawWindow(void)
{
    /* Desktop background */
    setfillstyle(SOLID_FILL, C_DESKTOP);
    bar(0, 0, 639, 479);

    /* Window background */
    setfillstyle(SOLID_FILL, C_BTN_FACE);
    bar(WIN_X, WIN_Y, WIN_X+WIN_W, WIN_Y+WIN_H);

    /* 3-D raised window border */
    raise3D(WIN_X, WIN_Y, WIN_X+WIN_W, WIN_Y+WIN_H);

    drawTitleBar();
}

/* Draw the board area with sunken cells */
void drawBoard(void)
{
    int r, c;
    int x, y;

    /* Board outer sunken frame */
    sink3D(BOARD_X - 4, BOARD_Y - 4,
           BOARD_X + BOARD_W + 4, BOARD_Y + BOARD_H + 4);

    /* Cell fills and borders */
    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            x = BOARD_X + c * CELL_W;
            y = BOARD_Y + r * CELL_H;
            setfillstyle(SOLID_FILL, C_BTN_HILIGHT);
            bar(x+2, y+2, x+CELL_W-2, y+CELL_H-2);
            sink3D(x, y, x+CELL_W, y+CELL_H);
        }
    }
}

/* ==================================================
   PIECE DRAWING
   ================================================== */
void drawX(int row, int col)
{
    int mg = 18;
    int x1 = BOARD_X + col * CELL_W + mg;
    int y1 = BOARD_Y + row * CELL_H + mg;
    int x2 = BOARD_X + col * CELL_W + CELL_W - mg;
    int y2 = BOARD_Y + row * CELL_H + CELL_H - mg;
    int i;

    setcolor(C_X_PIECE);
    for (i = -3; i <= 3; i++) {
        line(x1+i, y1, x2+i, y2);
        line(x1+i, y2, x2+i, y1);
    }
}

void drawO(int row, int col)
{
    int mg = 16;
    int cx = BOARD_X + col * CELL_W + CELL_W/2;
    int cy = BOARD_Y + row * CELL_H + CELL_H/2;
    int rx = CELL_W/2 - mg;
    int ry = CELL_H/2 - mg;
    int i;

    setcolor(C_O_PIECE);
    for (i = -3; i <= 3; i++)
        ellipse(cx, cy, 0, 360, rx+i, ry+i);
}

void drawAllPieces(void)
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++) {
            if (board[r][c] == 1) drawX(r, c);
            else if (board[r][c] == 2) drawO(r, c);
        }
}

/* Hover highlight over a cell */
void drawHover(int row, int col, int on)
{
    int x = BOARD_X + col * CELL_W + 2;
    int y = BOARD_Y + row * CELL_H + 2;
    int x2 = x + CELL_W - 4;
    int y2 = y + CELL_H - 4;
    setcolor(on ? C_HOVER : C_BTN_HILIGHT);
    rectangle(x, y, x2, y2);
    rectangle(x+1, y+1, x2-1, y2-1);
}

/* ==================================================
   STATUS BAR (Win95 sunken panel at bottom)
   ================================================== */
void drawStatus(void)
{
    int sx = WIN_X + 8;
    int sy = STATUS_Y;
    int sw = WIN_W - 16;
    int sh = 22;

    /* Clear status area */
    setfillstyle(SOLID_FILL, C_BTN_FACE);
    bar(WIN_X+2, sy - 6, WIN_X + WIN_W - 2, WIN_Y + WIN_H - 2);

    /* Sunken status panel */
    setfillstyle(SOLID_FILL, C_BTN_FACE);
    bar(sx+2, sy+2, sx+sw-2, sy+sh-2);
    sink3D(sx, sy, sx+sw, sy+sh);

    /* Status text */
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_TEXT);
    outtextxy(sx + 6, sy + sh/2, statusMsg);
}

/* Mode buttons */
void drawModeButtons(void)
{
    drawButton(BTN1_X, BTN_Y, BTN_W, BTN_H,
               "vs Computer", aiMode == 1);
    drawButton(BTN2_X, BTN_Y, BTN_W, BTN_H,
               "2 Players", aiMode == 0);
}

/* ==================================================
   WIN LINE
   ================================================== */
void drawWinLine(int r1, int c1, int r2, int c2)
{
    int x1 = BOARD_X + c1 * CELL_W + CELL_W/2;
    int y1 = BOARD_Y + r1 * CELL_H + CELL_H/2;
    int x2 = BOARD_X + c2 * CELL_W + CELL_W/2;
    int y2 = BOARD_Y + r2 * CELL_H + CELL_H/2;
    int i, j;

    for (j = 0; j < 4; j++) {
        setcolor((j % 2 == 0) ? C_WIN_FLASH : C_BTN_FACE);
        for (i = -3; i <= 3; i++) {
            if (x1 == x2)
                line(x1+i, y1, x2+i, y2);
            else if (y1 == y2)
                line(x1, y1+i, x2, y2+i);
            else {
                line(x1+i, y1, x2+i, y2);
                line(x1+i, y1+1, x2+i, y2+1);
            }
        }
        delay(160);
    }
    setcolor(C_WIN_FLASH);
    for (i = -3; i <= 3; i++) {
        if (x1 == x2)      line(x1+i, y1, x2+i, y2);
        else if (y1 == y2) line(x1, y1+i, x2, y2+i);
        else               line(x1+i, y1, x2+i, y2);
    }
}

/* ==================================================
   FULL REDRAW
   ================================================== */
void fullRedraw(void)
{
    mouseHide();
    drawWindow();
    drawModeButtons();
    drawBoard();
    drawAllPieces();
    drawStatus();
    mouseShow();
}

/* ==================================================
   GAME LOGIC
   ================================================== */
void resetGame(void)
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            board[r][c] = 0;

    curRow = 1; curCol = 1;
    currentPlayer = 1;
    gameOver = 0;
    winner   = 0;

    if (aiMode)
        strcpy(statusMsg, "Your turn  (You=X  AI=O)");
    else
        strcpy(statusMsg, "Player X's turn");
}

int checkWin(int p, int *wr1, int *wc1, int *wr2, int *wc2)
{
    int i;
    for (i = 0; i < 3; i++)
        if (board[i][0]==p && board[i][1]==p && board[i][2]==p)
            { *wr1=i;*wc1=0;*wr2=i;*wc2=2; return 1; }
    for (i = 0; i < 3; i++)
        if (board[0][i]==p && board[1][i]==p && board[2][i]==p)
            { *wr1=0;*wc1=i;*wr2=2;*wc2=i; return 1; }
    if (board[0][0]==p && board[1][1]==p && board[2][2]==p)
        { *wr1=0;*wc1=0;*wr2=2;*wc2=2; return 1; }
    if (board[0][2]==p && board[1][1]==p && board[2][0]==p)
        { *wr1=0;*wc1=2;*wr2=2;*wc2=0; return 1; }
    return 0;
}

int isBoardFull(void)
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            if (board[r][c] == 0) return 0;
    return 1;
}

/* ==================================================
   MINIMAX AI
   ================================================== */
int checkWinSimple(int p)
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

int minimax(int depth, int isMax)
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

void aiMove(void)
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
        mouseHide();
        drawO(bestR, bestC);
        mouseShow();
    }
}

/* Place piece at (curRow,curCol), handle win/draw, optionally trigger AI */
void placePiece(void)
{
    int wr1, wc1, wr2, wc2;

    if (board[curRow][curCol] != 0) return;

    board[curRow][curCol] = currentPlayer;
    mouseHide();
    if (currentPlayer == 1) drawX(curRow, curCol);
    else                    drawO(curRow, curCol);
    mouseShow();

    if (checkWin(currentPlayer, &wr1, &wc1, &wr2, &wc2)) {
        gameOver = 1; winner = currentPlayer;
        mouseHide();
        drawWinLine(wr1, wc1, wr2, wc2);
        mouseShow();
        if (currentPlayer == 1)
            strcpy(statusMsg, "X wins!  Press R to restart");
        else
            strcpy(statusMsg, (aiMode ? "AI wins!  Press R to restart"
                                      : "O wins!  Press R to restart"));
        mouseHide(); drawStatus(); mouseShow();
        return;
    }
    if (isBoardFull()) {
        gameOver = 1; winner = 0;
        strcpy(statusMsg, "Draw!  Press R to restart");
        mouseHide(); drawStatus(); mouseShow();
        return;
    }

    currentPlayer = (currentPlayer == 1) ? 2 : 1;

    if (aiMode && currentPlayer == 2) {
        strcpy(statusMsg, "AI is thinking...");
        mouseHide(); drawStatus(); mouseShow();
        delay(300);
        aiMove();

        if (checkWin(2, &wr1, &wc1, &wr2, &wc2)) {
            gameOver = 1; winner = 2;
            mouseHide(); drawWinLine(wr1, wc1, wr2, wc2); mouseShow();
            strcpy(statusMsg, "AI wins!  Press R to restart");
        } else if (isBoardFull()) {
            gameOver = 1; winner = 0;
            strcpy(statusMsg, "Draw!  Press R to restart");
        } else {
            currentPlayer = 1;
            strcpy(statusMsg, "Your turn");
        }
    } else {
        if (currentPlayer == 1)
            strcpy(statusMsg, "Player X's turn");
        else
            strcpy(statusMsg, "Player O's turn");
    }

    mouseHide(); drawStatus(); mouseShow();
}

/* ==================================================
   HIT TESTING
   ================================================== */

/* Returns 1 if (mx,my) is inside a board cell, sets *r/*c */
int hitCell(int mx, int my, int *r, int *c)
{
    int col = (mx - BOARD_X) / CELL_W;
    int row = (my - BOARD_Y) / CELL_H;
    if (mx < BOARD_X || mx >= BOARD_X + BOARD_W) return 0;
    if (my < BOARD_Y || my >= BOARD_Y + BOARD_H) return 0;
    *r = row; *c = col;
    return 1;
}

int hitButton(int mx, int my, int bx, int by, int bw, int bh)
{
    return (mx >= bx && mx <= bx+bw && my >= by && my <= by+bh);
}

/* ==================================================
   MAIN
   ================================================== */
int main(void)
{
    int gdriver = DETECT, gmode;
    int ch;
    int oldRow, oldCol;
    int hoverRow, hoverCol;
    int newHR, newHC;
    int hoverActive;

    initgraph(&gdriver, &gmode, "C:\\TC\\BGI");
    if (graphresult() != grOk) {
        printf("Graphics error - check BGI path.\n");
        return 1;
    }

    mouseReset();
    mouseShow();

    aiMode   = 1;
    hoverRow = -1; hoverCol = -1;
    hoverActive = 0;

    resetGame();
    fullRedraw();

    for (;;) {
        /* ---- Poll mouse ---- */
        mousePoll();

        /* ---- Keyboard ---- */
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
                resetGame();
                mouseHide(); fullRedraw(); mouseShow();
                hoverRow = -1; hoverCol = -1; hoverActive = 0;
                continue;
            }

            if (!gameOver) {
                oldRow = curRow; oldCol = curCol;

                if ((ch=='w'||ch=='W') && curRow > 0) curRow--;
                if ((ch=='s'||ch=='S') && curRow < 2) curRow++;
                if ((ch=='a'||ch=='A') && curCol > 0) curCol--;
                if ((ch=='d'||ch=='D') && curCol < 2) curCol++;

                if (curRow != oldRow || curCol != oldCol) {
                    mouseHide();
                    drawHover(oldRow, oldCol, 0);
                    if (board[oldRow][oldCol]==1) drawX(oldRow,oldCol);
                    else if (board[oldRow][oldCol]==2) drawO(oldRow,oldCol);
                    drawHover(curRow, curCol, 1);
                    mouseShow();
                }

                if (ch == 13 || ch == ' ') {
                    mouseHide();
                    drawHover(curRow, curCol, 0);
                    mouseShow();
                    placePiece();
                }
            }
        }

        /* ---- Mouse hover ---- */
        if (!gameOver && hitCell(mouseX, mouseY, &newHR, &newHC)) {
            if (newHR != hoverRow || newHC != hoverCol) {
                mouseHide();
                if (hoverActive) {
                    drawHover(hoverRow, hoverCol, 0);
                    if (board[hoverRow][hoverCol]==1) drawX(hoverRow,hoverCol);
                    else if (board[hoverRow][hoverCol]==2) drawO(hoverRow,hoverCol);
                }
                hoverRow = newHR; hoverCol = newHC; hoverActive = 1;
                if (board[hoverRow][hoverCol] == 0)
                    drawHover(hoverRow, hoverCol, 1);
                mouseShow();
            }
        } else if (hoverActive) {
            mouseHide();
            drawHover(hoverRow, hoverCol, 0);
            if (board[hoverRow][hoverCol]==1) drawX(hoverRow,hoverCol);
            else if (board[hoverRow][hoverCol]==2) drawO(hoverRow,hoverCol);
            mouseShow();
            hoverRow = -1; hoverCol = -1; hoverActive = 0;
        }

        /* ---- Mouse click ---- */
        if (mouseClicked()) {
            /* Mode buttons */
            if (hitButton(mouseX, mouseY, BTN1_X, BTN_Y, BTN_W, BTN_H)) {
                if (!aiMode) {
                    aiMode = 1;
                    resetGame();
                    mouseHide(); fullRedraw(); mouseShow();
                    hoverRow=-1; hoverCol=-1; hoverActive=0;
                }
            } else if (hitButton(mouseX, mouseY, BTN2_X, BTN_Y, BTN_W, BTN_H)) {
                if (aiMode) {
                    aiMode = 0;
                    resetGame();
                    mouseHide(); fullRedraw(); mouseShow();
                    hoverRow=-1; hoverCol=-1; hoverActive=0;
                }
            } else if (!gameOver) {
                /* Board cell click */
                if (hitCell(mouseX, mouseY, &curRow, &curCol)) {
                    mouseHide();
                    drawHover(curRow, curCol, 0);
                    mouseShow();
                    placePiece();
                    hoverRow=-1; hoverCol=-1; hoverActive=0;
                }
            } else {
                /* Click anywhere after game over = restart */
                resetGame();
                mouseHide(); fullRedraw(); mouseShow();
                hoverRow=-1; hoverCol=-1; hoverActive=0;
            }
        }
    }

    mouseHide();
    closegraph();
    return 0;
}
