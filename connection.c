#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <windows.h>
#include <time.h>
#include <math.h>

#pragma comment(lib, "ws2_32.lib")

#define SERVER_IP "140.124.184.220"
#define PORT 8888  // 根據你的重要連結更新為 8888

// =======================
// UI 同步變數與函式 (與 project_win.c 共享)
// =======================
#include <GL/glut.h>
extern int board[4][8];
extern int revealed[4][8];

static SOCKET _global_socket = INVALID_SOCKET;
static char _assigned_role[10] = ""; // "first" or "second"

// =======================
// 通訊與初始化模組
// =======================

int init_connection() {
    WSADATA wsa;
    struct sockaddr_in server;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return -1;
    if ((_global_socket = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET) return -1;

    server.sin_addr.s_addr = inet_addr(SERVER_IP);
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);

    if (connect(_global_socket, (struct sockaddr *)&server, sizeof(server)) < 0) {
        return -1;
    }
    printf("Connected to Dark Chess Server!\n");
    return 0;
}

void auto_join_room() {
    char user_input[100];
    char response[2000];
    while (1) {
        printf("\nPlease enter room_id to start (e.g. 03): ");
        fflush(stdout);
        if (fgets(user_input, sizeof(user_input), stdin) == NULL) break;
        
        // 移除換行符號
        user_input[strcspn(user_input, "\r\n")] = 0;
        
        char join_cmd[100];
        // 如果使用者沒有自己打 JOIN，我們幫他加
        if (strncmp(user_input, "JOIN", 4) == 0 || strncmp(user_input, "join", 4) == 0) {
            sprintf(join_cmd, "%s\n", user_input);
        } else {
            sprintf(join_cmd, "JOIN %s\n", user_input);
        }
        
        printf("[DEBUG] Sending: %s", join_cmd);
        int sent = send(_global_socket, join_cmd, strlen(join_cmd), 0);
        printf("[DEBUG] Sent %d bytes. Waiting for server response...\n", sent);

        int size = recv(_global_socket, response, 1999, 0);
        printf("[DEBUG] Received %d bytes from server.\n", size);
        if (size > 0) {
            response[size] = '\0';
            printf("[Server]: %s", response);
            if (strstr(response, "SUCCESS")) {
                // 提取 ROLE
                char* role_ptr = strstr(response, "ROLE ");
                if (role_ptr) {
                    sscanf(role_ptr + 5, "%s", _assigned_role);
                    printf("Assigned Role: %s\n", _assigned_role);
                }
                printf("Successfully entered the game loop.\n");
                break; 
            }
        }
        printf("Join failed, please try again.\n");
    }
}

void send_action(const char* action) {
    send(_global_socket, action, strlen(action), 0);
}

void receive_update(char* buffer, int len) {
    memset(buffer, 0, len);
    int size = recv(_global_socket, buffer, len - 1, 0);
    if (size > 0) buffer[size] = '\0';
}

void close_connection() {
    closesocket(_global_socket);
    WSACleanup();
}

// =======================
// 輔助與遊戲邏輯模組
// =======================

void get_piece_at(const char* json, int index, char* out_piece) {
    const char* board_start = strstr(json, "\"board\": [[");
    const char* p;
    if (!board_start) {
        board_start = strstr(json, "\"board\":[[");
        if (!board_start) {
            strcpy(out_piece, "Unknown");
            return;
        }
        p = board_start + 10;
    } else {
        p = board_start + 11;
    }
    for (int i = 0; i <= index; i++) {
        p = strchr(p, '\"');
        if (!p) break;
        p++;
        const char* end = strchr(p, '\"');
        if (!end) break;
        
        if (i == index) {
            int len = end - p;
            if (len > 31) len = 31;
            strncpy(out_piece, p, len);
            out_piece[len] = '\0';
            return;
        }
        p = end + 1;
    }
    strcpy(out_piece, "Unknown");
}

void get_role_color(const char* json, const char* role, char* out_color) {
    char search_key[20];
    sprintf(search_key, "\"%s\": \"", role);
    const char* p = strstr(json, search_key);
    if (!p) {
        sprintf(search_key, "\"%s\":\"", role);
        p = strstr(json, search_key);
    }
    if (p) {
        p += strlen(search_key);
        const char* end = strchr(p, '\"');
        if (end) {
            int len = end - p;
            strncpy(out_color, p, len);
            out_color[len] = '\0';
            return;
        }
    }
    strcpy(out_color, "None");
}

// 內部表示的棋子 ID
int getPieceId(const char* name) {
    if (strcmp(name, "Null") == 0 || strcmp(name, "Covered") == 0) return 0;
    if (strcmp(name, "Red_King") == 0) return 1;
    if (strcmp(name, "Red_Guard") == 0) return 2;
    if (strcmp(name, "Red_Elephant") == 0) return 3;
    if (strcmp(name, "Red_Car") == 0) return 4;
    if (strcmp(name, "Red_Horse") == 0) return 5;
    if (strcmp(name, "Red_Cannon") == 0) return 6;
    if (strcmp(name, "Red_Soldier") == 0) return 7;
    
    if (strcmp(name, "Black_King") == 0) return 8;
    if (strcmp(name, "Black_Guard") == 0) return 9;
    if (strcmp(name, "Black_Elephant") == 0) return 10;
    if (strcmp(name, "Black_Car") == 0) return 11;
    if (strcmp(name, "Black_Horse") == 0) return 12;
    if (strcmp(name, "Black_Cannon") == 0) return 13;
    if (strcmp(name, "Black_Soldier") == 0) return 14;
    return 0;
}

extern int getPieceColor(int p);
extern int getPieceValue(int p);

// 炮的隔山打牛計算
int net_countPiecesBetween(int r1, int c1, int r2, int c2, int b[4][8], int rev[4][8]) {
    int count = 0;
    if (r1 == r2) {
        int minC = (c1 < c2) ? c1 : c2;
        int maxC = (c1 > c2) ? c1 : c2;
        for (int c = minC + 1; c < maxC; c++) {
            if (rev[r1][c] == 0 || b[r1][c] != 0) count++; // 暗棋或是有翻開的棋子都算
        }
        return count;
    } else if (c1 == c2) {
        int minR = (r1 < r2) ? r1 : r2;
        int maxR = (r1 > r2) ? r1 : r2;
        for (int r = minR + 1; r < maxR; r++) {
            if (rev[r][c1] == 0 || b[r][c1] != 0) count++;
        }
        return count;
    }
    return -1;
}

// 規則判斷
int net_isValidMove(int r1, int c1, int r2, int c2, int b[4][8], int rev[4][8]) {
    int p1 = b[r1][c1];
    if (p1 == 0 || rev[r1][c1] == 0) return 0; // 不在已翻開狀態
    
    if (rev[r2][c2] == 0) return 0; // 目標是暗棋不能直接走過去
    
    int p2 = b[r2][c2]; 
    if (p2 != 0 && getPieceColor(p1) == getPieceColor(p2)) return 0; // 不能吃自己的

    int rA = (p1 > 7) ? p1 - 7 : p1; 
    int rB = (p2 > 7) ? p2 - 7 : p2; 
    int dist = abs(r1 - r2) + abs(c1 - c2);

    if (rA == 6) { 
        if (p2 == 0) return dist == 1; // 炮移動一步到空格
        else return net_countPiecesBetween(r1, c1, r2, c2, b, rev) == 1; // 炮吃子：中間必須剛好一顆
    } else { 
        if (dist != 1) return 0; 
        if (p2 == 0) return 1; 
        if (rA == 1 && rB == 7) return 0; // 帥不能吃卒
        if (rA == 7 && rB == 1) return 1; // 卒可以吃帥
        return rA <= rB; 
    }
}

// 決策大腦
void make_move(const char* json, const char* my_role_ab) {
    char my_color[10], opp_color[10];
    get_role_color(json, my_role_ab, my_color);
    strcpy(opp_color, strcmp(my_color, "Red") == 0 ? "Black" : "Red");

    int myColorId = 0;
    if (strcmp(my_color, "Red") == 0) myColorId = 1;
    else if (strcmp(my_color, "Black") == 0) myColorId = 2;

    int b[4][8];
    int rev[4][8];
    for (int i=0; i<32; i++) {
        char pStr[32];
        get_piece_at(json, i, pStr);
        int r = i / 8;
        int c = i % 8;
        if (strcmp(pStr, "Covered") == 0) {
            b[r][c] = 0; 
            rev[r][c] = 0;
            board[r][c] = -1; // 設為非 0 讓 UI 顯示覆蓋的棋子
            revealed[r][c] = 0;
        } else if (strcmp(pStr, "Null") == 0) {
            b[r][c] = 0;
            rev[r][c] = 1;
            board[r][c] = 0;
            revealed[r][c] = 1;
        } else {
            b[r][c] = getPieceId(pStr);
            rev[r][c] = 1;
            board[r][c] = b[r][c];
            revealed[r][c] = 1;
        }
    }
    glutPostRedisplay(); // 同步更新本地 UI 畫面

    int bestMoveR1 = -1, bestMoveC1 = -1;
    int bestMoveR2 = -1, bestMoveC2 = -1;
    int maxTargetValue = -1;

    // AI 邏輯：優先找尋可以吃的最高分棋子
    if (myColorId != 0) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 8; j++) {
                if (b[i][j] != 0 && rev[i][j] && getPieceColor(b[i][j]) == myColorId) {
                    for (int tr = 0; tr < 4; tr++) {
                        for (int tc = 0; tc < 8; tc++) {
                            if (b[tr][tc] != 0 && rev[tr][tc] && getPieceColor(b[tr][tc]) != myColorId) {
                                if (net_isValidMove(i, j, tr, tc, b, rev)) {
                                    int targetValue = getPieceValue(b[tr][tc]);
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
    }

    char action[32];
    if (maxTargetValue != -1) {
        // 執行吃子
        sprintf(action, "%d %d %d %d\n", bestMoveR1, bestMoveC1, bestMoveR2, bestMoveC2);
    } else {
        // 如果沒有東西可以吃，則隨機翻牌
        int unrev[32][2], unrev_count = 0;
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 8; j++) {
                if (rev[i][j] == 0) {
                    unrev[unrev_count][0] = i; 
                    unrev[unrev_count][1] = j; 
                    unrev_count++;
                }
            }
        }
        
        if (unrev_count > 0) {
            int idx = rand() % unrev_count;
            sprintf(action, "%d %d\n", unrev[idx][0], unrev[idx][1]);
        } else {
            // 如果都沒得翻，隨機走一步安全的步
            int moved = 0;
            if (myColorId != 0) {
                for (int i = 0; i < 4 && !moved; i++) {
                    for (int j = 0; j < 8 && !moved; j++) {
                        if (b[i][j] != 0 && rev[i][j] && getPieceColor(b[i][j]) == myColorId) {
                            int dirs[4][2] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
                            for (int d = 0; d < 4; d++) {
                                int nr = i + dirs[d][0], nc = j + dirs[d][1];
                                if (nr >= 0 && nr < 4 && nc >= 0 && nc < 8 && rev[nr][nc] && b[nr][nc] == 0) {
                                    if (net_isValidMove(i, j, nr, nc, b, rev)) {
                                        sprintf(action, "%d %d %d %d\n", i, j, nr, nc);
                                        moved = 1;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (!moved) {
                // 完全動不了的死局，隨便送出讓伺服器和局或判輸
                sprintf(action, "0 0 0 0\n"); 
            }
        }
    }

    printf("Sending action: %s", action);
    Sleep(2000); // Server 規定的延遲
    send_action(action);
}

// =======================
// 網路主執行緒 (被 project_win.c 呼叫)
// =======================

DWORD WINAPI network_main(LPVOID lpParam) {
    srand((unsigned int)time(NULL));
    char board_data[4000];
    int last_total_moves = -1;

    // 1. 初始化 TCP 連線
    if (init_connection() != 0) {
        printf("Failed to connect to server.\n");
        system("pause");
        return 1;
    }

    // 2. 自動處理 JOIN 房間與角色分配 (包含防錯與等待)
    auto_join_room();

    char my_role_ab[2] = "";
    if (strcmp(_assigned_role, "first") == 0) strcpy(my_role_ab, "A");
    else if (strcmp(_assigned_role, "second") == 0) strcpy(my_role_ab, "B");

    // TODO: 這裡的 enable_bot 應該根據網頁傳來的 JSON 決定
    int enable_bot = 1;

    printf("Waiting for game to start...\n");

    // 3. 進入等待與更新的無窮迴圈
    while (1) {
        receive_update(board_data, 4000);
        
        // 有時 recv 收到空資料
        if (strlen(board_data) == 0) {
            Sleep(100);
            continue;
        }

        if (strstr(board_data, "UPDATE")) {
            // 解析總步數，避免重複處理相同的狀態
            int current_total_moves = -1;
            char* moves_p = strstr(board_data, "\"total_moves\": ");
            if (moves_p) {
                sscanf(moves_p + 15, "%d", &current_total_moves);
            }

            const char* turn_role_p = strstr(board_data, "\"current_turn_role\": \"");
            if (turn_role_p) {
                turn_role_p += 22;
                char current_turn_role[2] = { turn_role_p[0], '\0' };
                
                // 【核心重點】只有在：
                // a. 輪到我們的角色 (my_role_ab)
                // b. 是新的盤面 (total_moves 改變，避免同一回合重複執行)
                if (strcmp(current_turn_role, my_role_ab) == 0 && current_total_moves != last_total_moves) {
                    if (enable_bot) {
                        printf("It's my turn (Role %s, Move %d). Auto-Bot Thinking...\n", my_role_ab, current_total_moves);
                        make_move(board_data, my_role_ab);
                    }
                    last_total_moves = current_total_moves;
                }
            }
        }
    }
    
    close_connection();
    return 0;
}
