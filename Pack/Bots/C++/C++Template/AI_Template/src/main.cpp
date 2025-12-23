#include <ai/Game.h>
#include <ai/AI.h>
#include <time.h>
#include <vector>
#include <cmath>

// --- HELPER FUNCTIONS (Rút gọn API) ---
float FlipX(float x, bool isT2) { return isT2 ? 21 - x : x; }
int FlipDir(int dir, bool isT2) {
    if (!isT2) return dir;
    return (dir == 2) ? 4 : (dir == 4) ? 2 : dir;
}

bool InRect(float x, float y, float x1, float x2, float y1, float y2) {
    return x >= x1 && x <= x2 && y >= y1 && y <= y2;
}

bool HaveBullet(float x1, float x2, float y1, float y2, int d) {
    AI* ai = AI::GetInstance();
    for (auto b : ai->GetEnemyBullets()) {
        if (b->IsAlive() && b->GetDirection() == d && b->GetTeam() == ai->GetOpponentTeam()) {
            if (InRect(b->GetX(), b->GetY(), x1, x2, y1, y2)) return true;
        }
    }
    return (d == 6 && (HaveBullet(x1, x2, y1, y2, 2) || HaveBullet(x1, x2, y1, y2, 4))) ||
        (d == 5 && (HaveBullet(x1, x2, y1, y2, 1) || HaveBullet(x1, x2, y1, y2, 3)));
}

bool HaveNongSungE(float x1, float x2, float y1, float y2) {
    AI* ai = AI::GetInstance();
    for (int i = 0; i < NUMBER_OF_TANK; i++) {
        Tank* t = ai->GetEnemyTank(i);
        if (t->GetHP() > 0 && InRect(t->GetX(), t->GetY(), x1 - 0.2, x2 + 0.2, y1 - 0.2, y2 + 0.2)) return true;
    }
    return false;
}

// --- MAIN AI LOGIC ---
void AI_Placement() {
    AI* p = AI::GetInstance(); bool t2 = (p->GetMyTeam() == TEAM_2);
    Game::PlaceTank(1, FlipX(5, t2), 8);
    Game::PlaceTank(2, FlipX(7, t2), 6);
    Game::PlaceTank(2, FlipX(7, t2), 15);
    Game::PlaceTank(1, FlipX(5, t2), 13);
}

void AI_Update() {
    AI* p = AI::GetInstance(); bool isT2 = (p->GetMyTeam() == TEAM_2);

    for (int i = 0; i < NUMBER_OF_TANK; i++) {
        Tank* t = p->GetMyTank(i);
        if (!t || t->GetHP() <= 0) continue;
        float tx = t->GetX(), ty = t->GetY();
        int moveDir = 0; bool shoot = false;

        // 1. Kiểm tra bắn địch (Ưu tiên)
        if (t->GetCoolDown() <= 0) {
            if (HaveNongSungE(tx - 0.2, tx + 0.2, 0, ty)) { moveDir = 1; shoot = true; }
            else if (HaveNongSungE(tx - 0.2, tx + 0.2, ty, 20)) { moveDir = 3; shoot = true; }
            else if (HaveNongSungE(tx, 20, ty - 0.2, ty + 0.2)) { moveDir = 2; shoot = true; }
            else if (HaveNongSungE(0, tx, ty - 0.2, ty + 0.2)) { moveDir = 4; shoot = true; }
        }

        // 2. Di chuyển chiến thuật & Né đạn
        if (!shoot) {
            // Né đạn
            if (HaveBullet(tx, tx + 5, ty - 1, ty, 4)) moveDir = 3;
            else if (HaveBullet(tx - 5, tx, ty - 1, ty, 2)) moveDir = 3;
            else if (HaveBullet(tx, tx + 5, ty, ty + 1, 4)) moveDir = 1;
            else if (HaveBullet(tx - 5, tx, ty, ty + 1, 2)) moveDir = 1;
            else {
                // KHÔI PHỤC LOGIC CHIẾN THUẬT (Sửa lỗi đứng yên)
                float rx = FlipX(tx, isT2); // Tọa độ tương đối theo Team
                switch (i) {
                case 0: // Phu Top: Giữ vị trí X=5, tuần tra Y 6-7
                    if (rx > 5.1) moveDir = FlipDir(4, isT2);
                    else if (ty < 6) moveDir = 3;
                    else if (ty > 7) moveDir = 1;
                    else moveDir = FlipDir(2, isT2);
                    break;
                case 1: case 2: { // Mid Tanks: Tiến đến vị trí bắn Tower
                    float targetY = (i == 1) ? 3.5 : 17.5;
                    if (rx < 8.5) moveDir = FlipDir(2, isT2);
                    else if (ty < targetY - 0.5) moveDir = 3;
                    else if (ty > targetY + 0.5) moveDir = 1;
                    else moveDir = FlipDir(2, isT2);
                    break;
                }
                case 3: // Phu Bot: Giữ vị trí X=5, tuần tra Y 14-15
                    if (rx > 5.1) moveDir = FlipDir(4, isT2);
                    else if (ty > 15) moveDir = 1;
                    else if (ty < 14) moveDir = 3;
                    else moveDir = FlipDir(2, isT2);
                    break;
                }
            }
        }
        if (moveDir != 0) Game::CommandTank(i, moveDir, !shoot, shoot);
    }

    // 3. Sử dụng Strike/EMP (Rút gọn)
    auto useSkill = [&](bool s) {
        for (int type = 1; type <= 3; type++) {
            for (int i = 0; i < NUMBER_OF_TANK; i++) {
                Tank* et = p->GetEnemyTank(i);
                if (et->GetHP() > 0 && et->GetType() == (s ? type : 4 - type)) {
                    s ? p->UseAirstrike(et->GetX(), et->GetY()) : p->UseEMP(et->GetX(), et->GetY());
                }
            }
        }
    };
    if (p->HasAirstrike()) useSkill(true);
    if (p->HasEMP()) useSkill(false);

    Game::GetInstance()->SendCommand();
}

#pragma region DONT TOUCH
int main(int argc, char* argv[]) {
    srand(clock());
#ifdef _WIN32
    WSADATA wsaData; WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    Game::CreateInstance();
    Game* p_Game = Game::GetInstance();
    if (p_Game->Connect(argc, argv) == -1) return -1;
    AI::GetInstance()->PlaceTank = &AI_Placement;
    AI::GetInstance()->Update = &AI_Update;
    p_Game->PollingFromServer();
    Game::DestroyInstance();
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
#pragma endregion