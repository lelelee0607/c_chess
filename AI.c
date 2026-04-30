#include <stdio.h>
#include <stdlib.h>

#define ROWS 4
#define COLS 8

// 宣告從主程式 (project_win.c) 中引入的變數與函式
extern int board[ROWS][COLS];
extern int revealed[ROWS][COLS];
extern int compColor;
extern int playerColor;

extern int getPieceColor(int p);
extern int isCompPiece(int p);
extern int isPlayerPiece(int p);
extern int isValidMove(int r1, int c1, int r2, int c2);
extern int isThreatened(int r, int c);

// 定義每種棋子的價值（點數），用來決定吃哪一個最划算
int getPieceValue(int p) {
    if (p == 0) return 0;
    int rank = (p > 7) ? p - 7 : p;
    switch(rank) {
        case 1: return 70; // 帥/將 (最大)
        case 2: return 60; // 仕/士
        case 3: return 50; // 相/象
        case 4: return 40; // 俥/車
        case 5: return 30; // 傌/馬
        case 6: return 50; // 炮/砲 (炮可以隔山打牛，實戰價值極高，給予 50 分)
        case 7: return 10; // 兵/卒 (最小，但能吃將/帥)
        default: return 0;
    }
}

// AI 執行核心：偵測並吃掉價值最高的棋子
int runAI() {
    int bestMoveR1 = -1, bestMoveC1 = -1;
    int bestMoveR2 = -1, bestMoveC2 = -1;
    int maxTargetValue = -1;

    // 1. 尋找所有己方(AI)已經翻開的棋子
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLS; j++) {
            if (board[i][j] != 0 && revealed[i][j] && isCompPiece(board[i][j])) {
                
                // 掃描棋盤上所有的敵方(玩家)棋子
                for (int tr = 0; tr < ROWS; tr++) {
                    for (int tc = 0; tc < COLS; tc++) {
                        if (board[tr][tc] != 0 && revealed[tr][tc] && isPlayerPiece(board[tr][tc])) {
                            
                            // 判斷是否符合暗棋規則吃掉目標 (包含炮的跳吃、兵吃帥等規則皆在 isValidMove 中處理)
                            if (isValidMove(i, j, tr, tc)) {
                                int targetValue = getPieceValue(board[tr][tc]);
                                
                                // 挑選點數最大（價值最高）的目標
                                if (targetValue > maxTargetValue) {
                                    maxTargetValue = targetValue;
                                    bestMoveR1 = i; bestMoveC1 = j;
                                    bestMoveR2 = tr; bestMoveC2 = tc;
                                }
                            }
                        }
                    }
                }
                
            }
        }
    }

    // 2. 如果有找到可以吃的棋子，執行「吃子」動作
    if (maxTargetValue != -1) {
        printf("AI decided to capture: Piece at (%d, %d) captured piece at (%d, %d)\n", bestMoveR1, bestMoveC1, bestMoveR2, bestMoveC2);
        
        // 執行移動與吃子
        board[bestMoveR2][bestMoveC2] = board[bestMoveR1][bestMoveC1];
        revealed[bestMoveR2][bestMoveC2] = 1;
        board[bestMoveR1][bestMoveC1] = 0;
        revealed[bestMoveR1][bestMoveC1] = 0;
        return 1; // 回傳 1 代表 AI 已經完成行動
    }

    // 3. 如果「沒有」可以吃的棋子，進行備用動作 (例如避險、隨機翻牌或安全移動)
    // 這裡先簡單放入預設的隨機翻牌邏輯，讓 AI 永遠有事做
    int unrev[32][2], count = 0;
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLS; j++) {
            if (!revealed[i][j] && board[i][j] != 0) {
                unrev[count][0] = i; unrev[count][1] = j; count++;
            }
        }
    }
    
    if (count > 0) {
        int idx = rand() % count;
        int r = unrev[idx][0], c = unrev[idx][1];
        revealed[r][c] = 1;
        
        // 如果 AI 是第一步翻牌，決定雙方顏色
        if (compColor == 0) {
            compColor = getPieceColor(board[r][c]);
            playerColor = (compColor == 1) ? 2 : 1;
        }
        printf("AI couldn't find any piece to capture, randomly flipped (%d, %d)\n", r, c);
        return 1; // 回傳 1 代表 AI 已經完成翻牌
    }

    return 0; // 無法進行任何動作
}
