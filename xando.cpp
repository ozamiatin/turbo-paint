/*
 * TIC TAC TOE - Turbo C++ BGI Graphics
 * Compile with: Turbo C++ 3.0 or Borland C++ 3.1
 * Graphics mode: VGA 640x480
 * Uses only plain ASCII - safe for DOS editors
 */

#include <graphics.h>
#include <stdlib.h>
#include <stdio.h>
#include <conio.h>
#include <dos.h>
#include <string.h>

/* ---- Constants ---- */
#define BOARD_X     120
#define BOARD_Y      80
#define CELL_W      130
#define CELL_H      100
#define BOARD_W     (CELL_W * 3)
#define BOARD_H     (CELL_H * 3)
#define MARGIN       18

#define COL_BG       BLACK
#define COL_GRID     CYAN
#define COL_X        LIGHTRED
#define COL_O        LIGHTGREEN
#define COL_TITLE    YELLOW
#define COL_STATUS   WHITE
#define COL_WIN      LIGHTMAGENTA
#define COL_CURSOR   LIGHTBLUE

/* ---- Globals ---- */
int  board[3][3];     /* 0=empty, 1=X, 2=O */
int  curRow, curCol;
int  currentPlayer;   /* 1=X, 2=O */
int  gameOver;
int  winner;          /* 0=draw, 1=X, 2=O */
char statusMsg[80];

/* ==================================================
   DRAWING HELPERS
   ================================================== */

int cellX(int col) { return BOARD_X + col * CELL_W; }
int cellY(int row) { return BOARD_Y + row * CELL_H; }

void drawBackground(void)
{
    int i, x, y;
    setbkcolor(COL_BG);
    cleardevice();

    /* Draw random stars */
    for (i = 0; i < 150; i++) {
        x = rand() % 640;
        y = rand() % 480;
        putpixel(x, y, (i % 3 == 0) ? WHITE : DARKGRAY);
    }
}

void thickLine(int x1, int y1, int x2, int y2, int col, int thick)
{
    int i;
    setcolor(col);
    for (i = -(thick / 2); i <= thick / 2; i++) {
        if (x1 == x2)
            line(x1 + i, y1, x2 + i, y2);
        else
            line(x1, y1 + i, x2, y2 + i);
    }
}

void drawGrid(void)
{
    int i;

    /* Vertical dividers */
    for (i = 1; i < 3; i++)
        thickLine(BOARD_X + i * CELL_W, BOARD_Y,
                  BOARD_X + i * CELL_W, BOARD_Y + BOARD_H,
                  COL_GRID, 4);

    /* Horizontal dividers */
    for (i = 1; i < 3; i++)
        thickLine(BOARD_X, BOARD_Y + i * CELL_H,
                  BOARD_X + BOARD_W, BOARD_Y + i * CELL_H,
                  COL_GRID, 4);

    /* Outer border */
    setcolor(COL_GRID);
    setlinestyle(SOLID_LINE, 0, THICK_WIDTH);
    rectangle(BOARD_X - 3, BOARD_Y - 3,
              BOARD_X + BOARD_W + 3, BOARD_Y + BOARD_H + 3);
    setlinestyle(SOLID_LINE, 0, NORM_WIDTH);
}

void drawX(int row, int col)
{
    int x1 = cellX(col) + MARGIN;
    int y1 = cellY(row) + MARGIN;
    int x2 = cellX(col) + CELL_W - MARGIN;
    int y2 = cellY(row) + CELL_H - MARGIN;
    int i;

    setcolor(COL_X);
    for (i = -2; i <= 2; i++) {
        line(x1 + i, y1, x2 + i, y2);
        line(x1 + i, y2, x2 + i, y1);
    }
}

void drawO(int row, int col)
{
    int cx = cellX(col) + CELL_W / 2;
    int cy = cellY(row) + CELL_H / 2;
    int rx = CELL_W / 2 - MARGIN;
    int ry = CELL_H / 2 - MARGIN;
    int i;

    setcolor(COL_O);
    for (i = -2; i <= 2; i++)
        ellipse(cx, cy, 0, 360, rx + i, ry + i);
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

void drawCursor(int row, int col, int on)
{
    int x1 = cellX(col) + 5;
    int y1 = cellY(row) + 5;
    int x2 = cellX(col) + CELL_W - 5;
    int y2 = cellY(row) + CELL_H - 5;

    setcolor(on ? COL_CURSOR : COL_BG);
    setlinestyle(DASHED_LINE, 0, NORM_WIDTH);
    rectangle(x1, y1, x2, y2);
    setlinestyle(SOLID_LINE, 0, NORM_WIDTH);
}

void drawTitle(void)
{
    settextstyle(TRIPLEX_FONT, HORIZ_DIR, 3);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    setcolor(COL_TITLE);
    outtextxy(320, 8, "TIC  TAC  TOE");

    setcolor(YELLOW);
    line(120, 52, 520, 52);
}

void drawStatus(void)
{
    int barY = BOARD_Y + BOARD_H + 18;

    setfillstyle(SOLID_FILL, COL_BG);
    bar(0, barY, 639, 479);

    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, 2);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    setcolor(COL_STATUS);
    outtextxy(320, barY, statusMsg);

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    setcolor(DARKGRAY);
    outtextxy(320, barY + 26,
        "Arrows/WASD=Move  Enter/Space=Place  R=Restart  Esc=Quit");
}

void drawWinLine(int r1, int c1, int r2, int c2)
{
    int x1 = cellX(c1) + CELL_W / 2;
    int y1 = cellY(r1) + CELL_H / 2;
    int x2 = cellX(c2) + CELL_W / 2;
    int y2 = cellY(r2) + CELL_H / 2;
    int i;

    /* Flash the winning line 3 times */
    for (i = 0; i < 3; i++) {
        thickLine(x1, y1, x2, y2, COL_WIN, 6);
        delay(150);
        thickLine(x1, y1, x2, y2, COL_BG, 6);
        delay(100);
    }
    thickLine(x1, y1, x2, y2, COL_WIN, 6);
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

    curRow = 1;
    curCol = 1;
    currentPlayer = 1;
    gameOver = 0;
    winner   = 0;
    strcpy(statusMsg, "Player X's Turn");
}

int checkWin(int p, int *wr1, int *wc1, int *wr2, int *wc2)
{
    int i;

    /* Rows */
    for (i = 0; i < 3; i++)
        if (board[i][0] == p && board[i][1] == p && board[i][2] == p) {
            *wr1 = i; *wc1 = 0; *wr2 = i; *wc2 = 2;
            return 1;
        }

    /* Columns */
    for (i = 0; i < 3; i++)
        if (board[0][i] == p && board[1][i] == p && board[2][i] == p) {
            *wr1 = 0; *wc1 = i; *wr2 = 2; *wc2 = i;
            return 1;
        }

    /* Diagonal top-left to bottom-right */
    if (board[0][0] == p && board[1][1] == p && board[2][2] == p) {
        *wr1 = 0; *wc1 = 0; *wr2 = 2; *wc2 = 2;
        return 1;
    }

    /* Diagonal top-right to bottom-left */
    if (board[0][2] == p && board[1][1] == p && board[2][0] == p) {
        *wr1 = 0; *wc1 = 2; *wr2 = 2; *wc2 = 0;
        return 1;
    }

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

void placePiece(void)
{
    int wr1, wc1, wr2, wc2;

    if (board[curRow][curCol] != 0)
        return;   /* cell already taken */

    board[curRow][curCol] = currentPlayer;

    if (currentPlayer == 1)
        drawX(curRow, curCol);
    else
        drawO(curRow, curCol);

    if (checkWin(currentPlayer, &wr1, &wc1, &wr2, &wc2)) {
        gameOver = 1;
        winner   = currentPlayer;
        drawWinLine(wr1, wc1, wr2, wc2);
        if (currentPlayer == 1)
            strcpy(statusMsg, "** Player X Wins! ** Press R to restart");
        else
            strcpy(statusMsg, "** Player O Wins! ** Press R to restart");
    } else if (isBoardFull()) {
        gameOver = 1;
        winner   = 0;
        strcpy(statusMsg, "** Draw! ** Press R to restart");
    } else {
        currentPlayer = (currentPlayer == 1) ? 2 : 1;
        if (currentPlayer == 1)
            strcpy(statusMsg, "Player X's Turn");
        else
            strcpy(statusMsg, "Player O's Turn");
    }
}

/* ==================================================
   FULL SCREEN REDRAW
   ================================================== */

void fullRedraw(void)
{
    drawBackground();
    drawTitle();
    drawGrid();
    drawAllPieces();
    if (!gameOver)
        drawCursor(curRow, curCol, 1);
    drawStatus();
}

/* ==================================================
   MAIN
   ================================================== */

int main(void)
{
    int gdriver = DETECT, gmode;
    int ch;
    int oldRow, oldCol;

    initgraph(&gdriver, &gmode, "C:\\TC\\BGI");
    if (graphresult() != grOk) {
        printf("Graphics init failed! Check BGI path.\n");
        return 1;
    }

    srand(42);
    resetGame();
    fullRedraw();

    for (;;) {
        if (!kbhit()) continue;

        ch = getch();

        /* Arrow keys send two bytes: 0 then scan code */
        if (ch == 0 || ch == 0xE0) {
            ch = getch();
            if (ch == 72) ch = 'w';   /* Up    */
            if (ch == 80) ch = 's';   /* Down  */
            if (ch == 75) ch = 'a';   /* Left  */
            if (ch == 77) ch = 'd';   /* Right */
        }

        if (ch == 27) break;   /* Esc = quit */

        if (ch == 'r' || ch == 'R') {
            resetGame();
            fullRedraw();
            continue;
        }

        if (gameOver) continue;

        oldRow = curRow;
        oldCol = curCol;

        if ((ch == 'w' || ch == 'W') && curRow > 0) curRow--;
        if ((ch == 's' || ch == 'S') && curRow < 2) curRow++;
        if ((ch == 'a' || ch == 'A') && curCol > 0) curCol--;
        if ((ch == 'd' || ch == 'D') && curCol < 2) curCol++;

        if (curRow != oldRow || curCol != oldCol) {
            /* Erase old cursor highlight */
            drawCursor(oldRow, oldCol, 0);
            /* Restore any piece that was under the cursor */
            if      (board[oldRow][oldCol] == 1) drawX(oldRow, oldCol);
            else if (board[oldRow][oldCol] == 2) drawO(oldRow, oldCol);
            /* Draw new cursor */
            drawCursor(curRow, curCol, 1);
        }

        /* Place piece on Enter or Space */
        if (ch == 13 || ch == ' ') {
            drawCursor(curRow, curCol, 0);
            placePiece();
            drawStatus();
            if (!gameOver)
                drawCursor(curRow, curCol, 1);
        }
    }

    closegraph();
    return 0;
}
