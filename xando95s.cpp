/*
 * TIC TAC TOE - Turbo C++ BGI Graphics
 * Windows 95 color scheme + Mouse + AI (minimax) + Score
 * Compile: Turbo C++ 3.0 / Borland C++ 3.1  VGA 640x480
 * Pure 7-bit ASCII - safe for DOS editors
 *
 * COLOR STRATEGY:
 *   In 16-color EGA/VGA mode, setpalette() takes EGA color
 *   constants (0-15), NOT RGB values. setrgbpalette() needs
 *   256-color mode which BGI DETECT does not give us.
 *   So we use the fixed EGA palette as-is and pick the
 *   closest EGA color to each Win95 UI element:
 *
 *   C_DESKTOP   CYAN        closest to Win95 teal #008080
 *   C_FACE      LIGHTGRAY   Win95 button face #C0C0C0
 *   C_HILIGHT   WHITE       raised edge highlight
 *   C_SHADOW    DARKGRAY    sunken edge shadow
 *   C_DKSHADOW  BLACK       outer dark shadow
 *   C_WHITE     WHITE       cell / status background
 *   C_HOVER     LIGHTBLUE   cell hover highlight
 *   C_TITLEBAR  BLUE        title bar fill
 *   C_TITLETEXT WHITE       title bar text
 *   C_BLACK     BLACK       normal text
 *   C_RED       RED         X piece
 *   C_NAVY_O    BLUE        O piece
 *   C_YELLOW    YELLOW      win flash line
 */

#include <graphics.h>
#include <stdlib.h>
#include <stdio.h>
#include <conio.h>
#include <dos.h>
#include <string.h>

/* ---- Color names mapped to EGA constants ---- */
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

/* ---- Layout ---- */
#define WIN_X        50
#define WIN_Y        20
#define WIN_W        540
#define WIN_H        440
#define TITLEBAR_H   22

#define BOARD_X      (WIN_X + 20)
#define BOARD_Y      (WIN_Y + TITLEBAR_H + 62)
#define CELL_W       166
#define CELL_H       100
#define BOARD_W      (CELL_W * 3)
#define BOARD_H      (CELL_H * 3)

#define STATUS_Y     (WIN_Y + WIN_H - 30)

#define BTN_W        115
#define BTN_H        22
#define BTN1_X       (WIN_X + 20)
#define BTN2_X       (WIN_X + 148)
#define BTN_Y        (WIN_Y + TITLEBAR_H + 10)

#define SCORE_X      (WIN_X + WIN_W - 160)
#define SCORE_Y      (WIN_Y + TITLEBAR_H + 6)
#define SCORE_W      145
#define SCORE_H      30

/* ---- Globals ---- */
int board[3][3];
int curRow, curCol;
int currentPlayer;
int gameOver;
int winner;
char statusMsg[80];
int aiMode;
int scoreX, scoreO, scoreDraw;

int mouseOK;
int mouseX, mouseY;
int mouseLB, lastLB;

/* ==================================================
   MOUSE (INT 33h)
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
    r.x.ax = 1; int86(0x33, &r, &r);
}

void mouseHide(void)
{
    union REGS r;
    if (!mouseOK) return;
    r.x.ax = 2; int86(0x33, &r, &r);
}

void mousePoll(void)
{
    union REGS r;
    if (!mouseOK) { mouseLB = 0; return; }
    r.x.ax = 3;
    int86(0x33, &r, &r);
    mouseX  = r.x.cx;
    mouseY  = r.x.dx;
    lastLB  = mouseLB;
    mouseLB = (r.x.bx & 1) ? 1 : 0;
}

int mouseClicked(void) { return (mouseLB && !lastLB); }

/* ==================================================
   WIN95 3-D PRIMITIVES
   ================================================== */
void raise3D(int x1, int y1, int x2, int y2)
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

void sink3D(int x1, int y1, int x2, int y2)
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

void drawButton(int x, int y, int w, int h, char *label, int pressed)
{
    setfillstyle(SOLID_FILL, C_FACE);
    bar(x+1, y+1, x+w-1, y+h-1);
    if (pressed) sink3D(x, y, x+w, y+h);
    else         raise3D(x, y, x+w, y+h);
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(x + w/2, y + h/2, label);
}

/* ==================================================
   TITLE BAR
   Fills left half dark navy, right half bright blue,
   so it looks like the classic Win95 gradient.
   ================================================== */
void drawTitleBar(void)
{
    int i, tw, th, tx, ty, half;

    tx = WIN_X + 2;
    ty = WIN_Y + 2;
    tw = WIN_W - 24;
    th = TITLEBAR_H - 2;
    half = tw / 2;

    /* Left half: dark blue */
    setfillstyle(SOLID_FILL, C_TITLEBAR);
    bar(tx, ty, tx + half, ty + th);

    /* Right half: light blue */
    setfillstyle(SOLID_FILL, C_TITLEBAR2);
    bar(tx + half + 1, ty, tx + tw, ty + th);

    /* Tiny icon box */
    setfillstyle(SOLID_FILL, C_DKSHADOW);
    bar(tx + 2, ty + 3, tx + 14, ty + th - 3);
    raise3D(tx + 2, ty + 3, tx + 14, ty + th - 3);

    /* Title text */
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_TITLETEXT);
    outtextxy(tx + 20, ty + th/2, "Tic Tac Toe");

    /* Close button */
    drawButton(WIN_X + WIN_W - 20, WIN_Y + 3, 16, TITLEBAR_H - 4, "X", 0);
}

/* ==================================================
   WINDOW
   ================================================== */
void drawWindow(void)
{
    setfillstyle(SOLID_FILL, C_DESKTOP);
    bar(0, 0, 639, 479);

    setfillstyle(SOLID_FILL, C_FACE);
    bar(WIN_X, WIN_Y, WIN_X + WIN_W, WIN_Y + WIN_H);

    raise3D(WIN_X, WIN_Y, WIN_X + WIN_W, WIN_Y + WIN_H);
    drawTitleBar();
}

/* ==================================================
   BOARD
   ================================================== */
void drawBoard(void)
{
    int r, c, x, y;

    sink3D(BOARD_X - 4, BOARD_Y - 4,
           BOARD_X + BOARD_W + 4, BOARD_Y + BOARD_H + 4);

    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            x = BOARD_X + c * CELL_W;
            y = BOARD_Y + r * CELL_H;
            setfillstyle(SOLID_FILL, C_WHITE);
            bar(x + 3, y + 3, x + CELL_W - 3, y + CELL_H - 3);
            sink3D(x, y, x + CELL_W, y + CELL_H);
        }
    }
}

/* ==================================================
   PIECES
   ================================================== */
void drawX(int row, int col)
{
    int mg = 20;
    int x1 = BOARD_X + col * CELL_W + mg;
    int y1 = BOARD_Y + row * CELL_H + mg;
    int x2 = BOARD_X + col * CELL_W + CELL_W - mg;
    int y2 = BOARD_Y + row * CELL_H + CELL_H - mg;
    int i;
    setcolor(C_RED);
    for (i = -3; i <= 3; i++) {
        line(x1+i, y1, x2+i, y2);
        line(x1+i, y2, x2+i, y1);
    }
}

void drawO(int row, int col)
{
    int mg = 14;
    int cx = BOARD_X + col * CELL_W + CELL_W / 2;
    int cy = BOARD_Y + row * CELL_H + CELL_H / 2;
    int rx = CELL_W / 2 - mg;
    int ry = CELL_H / 2 - mg;
    int i;
    setcolor(C_NAVY_O);
    for (i = -3; i <= 3; i++)
        ellipse(cx, cy, 0, 360, rx + i, ry + i);
}

void drawAllPieces(void)
{
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++) {
            if      (board[r][c] == 1) drawX(r, c);
            else if (board[r][c] == 2) drawO(r, c);
        }
}

void drawHover(int row, int col, int on)
{
    int x  = BOARD_X + col * CELL_W + 3;
    int y  = BOARD_Y + row * CELL_H + 3;
    int x2 = x + CELL_W - 6;
    int y2 = y + CELL_H - 6;
    setcolor(on ? C_HOVER : C_WHITE);
    rectangle(x,   y,   x2,   y2);
    rectangle(x+1, y+1, x2-1, y2-1);
}

/* ==================================================
   SCORE PANEL
   ================================================== */
void drawScore(void)
{
    char buf[40];

    setfillstyle(SOLID_FILL, C_FACE);
    bar(SCORE_X - 2, SCORE_Y - 2,
        SCORE_X + SCORE_W + 2, SCORE_Y + SCORE_H + 2);
    sink3D(SCORE_X, SCORE_Y, SCORE_X + SCORE_W, SCORE_Y + SCORE_H);

    setfillstyle(SOLID_FILL, C_WHITE);
    bar(SCORE_X + 2, SCORE_Y + 2,
        SCORE_X + SCORE_W - 2, SCORE_Y + SCORE_H - 2);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    setcolor(C_BLACK);

    sprintf(buf, "X:%d  O:%d  D:%d", scoreX, scoreO, scoreDraw);
    outtextxy(SCORE_X + 5, SCORE_Y + 5, buf);
    outtextxy(SCORE_X + 5, SCORE_Y + 17,
              (aiMode ? "Mode: vs AI" : "Mode: 2P   "));
}

/* ==================================================
   STATUS BAR
   ================================================== */
void drawStatus(void)
{
    int sx = WIN_X + 8;
    int sy = STATUS_Y;
    int sw = WIN_W - 16;
    int sh = 22;

    setfillstyle(SOLID_FILL, C_FACE);
    bar(WIN_X + 2, sy - 4, WIN_X + WIN_W - 2, WIN_Y + WIN_H - 2);

    setfillstyle(SOLID_FILL, C_WHITE);
    bar(sx + 2, sy + 2, sx + sw - 2, sy + sh - 2);
    sink3D(sx, sy, sx + sw, sy + sh);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(C_BLACK);
    outtextxy(sx + 6, sy + sh / 2, statusMsg);
}

/* ==================================================
   MODE BUTTONS
   ================================================== */
void drawModeButtons(void)
{
    drawButton(BTN1_X, BTN_Y, BTN_W, BTN_H, "vs Computer", aiMode == 1);
    drawButton(BTN2_X, BTN_Y, BTN_W, BTN_H, "2 Players",   aiMode == 0);
}

/* ==================================================
   WIN LINE  (flashing yellow)
   ================================================== */
void drawWinLine(int r1, int c1, int r2, int c2)
{
    int x1 = BOARD_X + c1 * CELL_W + CELL_W / 2;
    int y1 = BOARD_Y + r1 * CELL_H + CELL_H / 2;
    int x2 = BOARD_X + c2 * CELL_W + CELL_W / 2;
    int y2 = BOARD_Y + r2 * CELL_H + CELL_H / 2;
    int i, j, col;

    for (j = 0; j < 5; j++) {
        col = (j % 2 == 0) ? C_YELLOW : C_WHITE;
        setcolor(col);
        for (i = -3; i <= 3; i++) {
            if (x1 == x2)
                line(x1+i, y1, x2+i, y2);
            else if (y1 == y2)
                line(x1, y1+i, x2, y2+i);
            else {
                line(x1+i, y1, x2+i, y2);
                line(x1, y1+i, x2, y2+i);
            }
        }
        delay(150);
    }
    setcolor(C_YELLOW);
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
    drawScore();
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

/* ==================================================
   PLACE PIECE
   ================================================== */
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
        mouseHide(); drawWinLine(wr1, wc1, wr2, wc2); mouseShow();
        if (currentPlayer == 1) {
            scoreX++;
            strcpy(statusMsg,
                   aiMode ? "You win!  Click or R to restart"
                           : "X wins!   R to restart");
        } else {
            scoreO++;
            strcpy(statusMsg,
                   aiMode ? "AI wins!  Click or R to restart"
                           : "O wins!   R to restart");
        }
        mouseHide(); drawScore(); drawStatus(); mouseShow();
        return;
    }
    if (isBoardFull()) {
        gameOver = 1; winner = 0;
        scoreDraw++;
        strcpy(statusMsg, "Draw!  Click or R to restart");
        mouseHide(); drawScore(); drawStatus(); mouseShow();
        return;
    }

    currentPlayer = (currentPlayer == 1) ? 2 : 1;

    if (aiMode && currentPlayer == 2) {
        strcpy(statusMsg, "AI is thinking...");
        mouseHide(); drawStatus(); mouseShow();
        delay(250);
        aiMove();

        if (checkWin(2, &wr1, &wc1, &wr2, &wc2)) {
            gameOver = 1; winner = 2;
            scoreO++;
            mouseHide(); drawWinLine(wr1, wc1, wr2, wc2); mouseShow();
            strcpy(statusMsg, "AI wins!  Click or R to restart");
        } else if (isBoardFull()) {
            gameOver = 1; winner = 0;
            scoreDraw++;
            strcpy(statusMsg, "Draw!  Click or R to restart");
        } else {
            currentPlayer = 1;
            strcpy(statusMsg, "Your turn");
        }
        mouseHide(); drawScore(); drawStatus(); mouseShow();
    } else {
        strcpy(statusMsg,
               (currentPlayer == 1) ? "Player X's turn" : "Player O's turn");
        mouseHide(); drawStatus(); mouseShow();
    }
}

/* ==================================================
   HIT TESTING
   ================================================== */
int hitCell(int mx, int my, int *r, int *c)
{
    int col, row;
    if (mx < BOARD_X || mx >= BOARD_X + BOARD_W) return 0;
    if (my < BOARD_Y || my >= BOARD_Y + BOARD_H) return 0;
    col = (mx - BOARD_X) / CELL_W;
    row = (my - BOARD_Y) / CELL_H;
    if (col < 0 || col > 2 || row < 0 || row > 2) return 0;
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
    int hoverRow, hoverCol, hoverActive;
    int newHR, newHC;

    initgraph(&gdriver, &gmode, "C:\\TC\\BGI");
    if (graphresult() != grOk) {
        printf("Graphics error - check BGI path.\n");
        return 1;
    }

    mouseReset();
    mouseShow();

    aiMode    = 1;
    scoreX    = 0; scoreO = 0; scoreDraw = 0;
    hoverRow  = -1; hoverCol = -1; hoverActive = 0;
    mouseLB   = 0; lastLB = 0;

    resetGame();
    fullRedraw();

    for (;;) {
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
                if (hitCell(mouseX, mouseY, &curRow, &curCol)) {
                    mouseHide();
                    drawHover(curRow, curCol, 0);
                    mouseShow();
                    placePiece();
                    hoverRow=-1; hoverCol=-1; hoverActive=0;
                }
            } else {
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
