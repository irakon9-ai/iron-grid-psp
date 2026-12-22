#include <SDL2/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

constexpr int SCREEN_W = 480;
constexpr int SCREEN_H = 272;
constexpr int GRID_TILES = 13;
constexpr int SUB_PER_TILE = 2;
constexpr int SUB_GRID = GRID_TILES * SUB_PER_TILE;
constexpr int SUB_PX = 10;
constexpr int FIELD_PX = SUB_GRID * SUB_PX;
constexpr int FIELD_X = (SCREEN_W - FIELD_PX) / 2;
constexpr int FIELD_Y = (SCREEN_H - FIELD_PX) / 2;

constexpr int BTN_TRIANGLE = 0;
constexpr int BTN_CROSS = 2;
constexpr int BTN_SQUARE = 3;
constexpr int BTN_DOWN = 6;
constexpr int BTN_LEFT = 7;
constexpr int BTN_UP = 8;
constexpr int BTN_RIGHT = 9;
constexpr int BTN_START = 11;

enum SubTile : uint8_t {
    EMPTY = 0,
    BRICK = 1,
    STEEL = 2,
    WATER = 3,
    BUSH = 4,
    BASE = 5,
    BASE_DEAD = 6
};

enum Dir : int { UP = 0, RIGHT = 1, DOWN = 2, LEFT = 3 };

struct Vec2 { float x, y; };

struct Tank {
    float x = 0.0f;
    float y = 0.0f;
    float size = 16.0f;
    Dir dir = UP;
    float speed = 58.0f;
    int hp = 3;
    int tier = 1;
    float fireCooldown = 0.0f;
    float aiTurnTimer = 0.0f;
    bool alive = true;
    bool isPlayer = false;
};

struct Bullet {
    float x = 0.0f;
    float y = 0.0f;
    Dir dir = UP;
    float speed = 155.0f;
    bool fromPlayer = false;
    bool breaksSteel = false;
    bool alive = true;
};

Dir dirFromIndex(int d) { return static_cast<Dir>((d + 4) % 4); }

Vec2 dirVec(Dir d) {
    switch (d) {
        case UP: return {0.0f, -1.0f};
        case RIGHT: return {1.0f, 0.0f};
        case DOWN: return {0.0f, 1.0f};
        case LEFT: return {-1.0f, 0.0f};
    }
    return {0.0f, -1.0f};
}

bool rectsOverlap(float ax, float ay, float aw, float ah,
                  float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

bool loadStageFile(const char* path, std::array<SubTile, SUB_GRID * SUB_GRID>& grid) {
    FILE* fp = std::fopen(path, "r");
    if (!fp) return false;

    grid.fill(EMPTY);
    char line[64];
    int ty = 0;
    while (ty < GRID_TILES && std::fgets(line, sizeof(line), fp)) {
        for (int tx = 0; tx < GRID_TILES && line[tx] != '\0' && line[tx] != '\n'; ++tx) {
            SubTile t = EMPTY;
            switch (line[tx]) {
                case '#': t = BRICK; break;
                case '@': t = STEEL; break;
                case '~': t = WATER; break;
                case '%': t = BUSH; break;
                case 'B': t = BASE; break;
                default: t = EMPTY; break;
            }
            for (int sy = 0; sy < SUB_PER_TILE; ++sy) {
                for (int sx = 0; sx < SUB_PER_TILE; ++sx) {
                    grid[(ty * SUB_PER_TILE + sy) * SUB_GRID + (tx * SUB_PER_TILE + sx)] = t;
                }
            }
        }
        ++ty;
    }
    std::fclose(fp);
    return ty == GRID_TILES;
}

void drawCustomBrickSubTile(SDL_Renderer* r, int x, int y, int size, int sx, int sy) {
    SDL_Rect cell{x, y, size, size};
    SDL_SetRenderDrawColor(r, 186, 74, 34, 255);
    SDL_RenderFillRect(r, &cell);

    SDL_SetRenderDrawColor(r, 216, 108, 56, 255);
    SDL_RenderDrawLine(r, x, y, x + size - 1, y);
    SDL_RenderDrawLine(r, x, y, x, y + size - 1);

    SDL_SetRenderDrawColor(r, 90, 32, 16, 255);
    SDL_RenderDrawLine(r, x, y + size - 1, x + size - 1, y + size - 1);
    SDL_RenderDrawLine(r, x + size - 1, y, x + size - 1, y + size - 1);

    int notch = ((sx + sy) % 2 == 0) ? 2 : (size - 4);
    SDL_Rect innerCut{x + notch, y + notch, 2, 2};
    SDL_RenderFillRect(r, &innerCut);
}

class IronGridGame {
public:
    IronGridGame() { resetStage(1); }

    void resetStage(int stageNum) {
        stage = stageNum;
        if (stageNum == 1) score = 0;
        enemiesTotal = 21;
        enemiesDefeated = 0;
        enemiesSpawned = 0;
        spawnTimer = 0.5f;
        shopOpen = false;
        gameOver = false;
        stageClear = false;
        bullets.clear();
        enemies.clear();

        char path[64];
        std::snprintf(path, sizeof(path), "levels/stage_%03d.txt", stageNum);
        if (!loadStageFile(path, grid)) {
            loadFallbackMap();
        }

        player = Tank{};
        player.x = 4 * 20.0f + 2.0f;
        player.y = 12 * 20.0f + 2.0f;
        player.dir = UP;
        player.hp = 3;
        player.tier = 1;
        player.isPlayer = true;
    }

    void handleButtonDown(int btn) {
        if (gameOver || stageClear) {
            if (btn == BTN_START || btn == BTN_CROSS) {
                int nextStage = stageClear ? ((stage % 100) + 1) : 1;
                resetStage(nextStage);
            }
            return;
        }
        if (btn == BTN_TRIANGLE) {
            shopOpen = !shopOpen;
            return;
        }
        if (shopOpen) {
            if (btn == BTN_CROSS && score >= 100 && player.hp < 5) {
                score -= 100;
                player.hp += 1;
            } else if (btn == BTN_SQUARE && score >= 200 && player.tier < 3) {
                score -= 200;
                player.tier += 1;
            }
            return;
        }
        if (btn == BTN_CROSS || btn == BTN_SQUARE) {
            tryFire(player);
        }
    }

    void update(float dt, const bool* held) {
        if (shopOpen || gameOver || stageClear) return;

        player.fireCooldown = std::max(0.0f, player.fireCooldown - dt);

        int moveDir = -1;
        if (held[BTN_UP]) moveDir = UP;
        else if (held[BTN_DOWN]) moveDir = DOWN;
        else if (held[BTN_LEFT]) moveDir = LEFT;
        else if (held[BTN_RIGHT]) moveDir = RIGHT;

        if (moveDir != -1) {
            player.dir = static_cast<Dir>(moveDir);
            moveTank(player, dt);
        }
        if (held[BTN_SQUARE]) {
            tryFire(player);
        }

        spawnTimer -= dt;
        if (spawnTimer <= 0.0f && enemiesSpawned < enemiesTotal && enemies.size() < 4) {
            spawnEnemy();
            spawnTimer = 2.6f;
        }

        for (Tank& e : enemies) {
            if (!e.alive) continue;
            e.fireCooldown = std::max(0.0f, e.fireCooldown - dt);
            e.aiTurnTimer -= dt;
            if (!moveTank(e, dt) || e.aiTurnTimer <= 0.0f) {
                e.dir = dirFromIndex(std::rand() % 4);
                e.aiTurnTimer = 0.8f + (std::rand() % 120) / 100.0f;
            }
            if (e.fireCooldown <= 0.0f && (std::rand() % 100) < 4) {
                tryFire(e);
            }
        }

        updateBullets(dt);

        enemies.erase(
            std::remove_if(enemies.begin(), enemies.end(), [](const Tank& t) { return !t.alive; }),
            enemies.end());
        bullets.erase(
            std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return !b.alive; }),
            bullets.end());

        if (enemiesDefeated >= enemiesTotal) stageClear = true;
    }

    void render(SDL_Renderer* r) const {
        SDL_SetRenderDrawColor(r, 24, 24, 28, 255);
        SDL_RenderClear(r);

        SDL_Rect fieldRect{FIELD_X, FIELD_Y, FIELD_PX, FIELD_PX};
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &fieldRect);

        for (int sy = 0; sy < SUB_GRID; ++sy) {
            for (int sx = 0; sx < SUB_GRID; ++sx) {
                SubTile t = getSub(sx, sy);
                if (t == EMPTY || t == BUSH) continue;
                SDL_Rect cell{FIELD_X + sx * SUB_PX, FIELD_Y + sy * SUB_PX, SUB_PX, SUB_PX};
                switch (t) {
                    case BRICK:
                        drawCustomBrickSubTile(r, cell.x, cell.y, SUB_PX, sx, sy);
                        break;
                    case STEEL:
                        SDL_SetRenderDrawColor(r, 185, 192, 200, 255);
                        SDL_RenderFillRect(r, &cell);
                        break;
                    case WATER:
                        SDL_SetRenderDrawColor(r, 34, 98, 214, 255);
                        SDL_RenderFillRect(r, &cell);
                        break;
                    case BASE:
                        SDL_SetRenderDrawColor(r, 240, 204, 68, 255);
                        SDL_RenderFillRect(r, &cell);
                        break;
                    case BASE_DEAD:
                        SDL_SetRenderDrawColor(r, 95, 42, 42, 255);
                        SDL_RenderFillRect(r, &cell);
                        break;
                    default:
                        break;
                }
            }
        }

        if (player.alive) drawTank(r, player, 242, 202, 56);
        for (const Tank& e : enemies) {
            if (e.alive) drawTank(r, e, 210, 216, 224);
        }

        SDL_SetRenderDrawColor(r, 255, 248, 220, 255);
        for (const Bullet& b : bullets) {
            if (!b.alive) continue;
            SDL_Rect br{FIELD_X + static_cast<int>(b.x) - 2,
                        FIELD_Y + static_cast<int>(b.y) - 2, 4, 4};
            SDL_RenderFillRect(r, &br);
        }

        for (int sy = 0; sy < SUB_GRID; ++sy) {
            for (int sx = 0; sx < SUB_GRID; ++sx) {
                if (getSub(sx, sy) != BUSH) continue;
                SDL_Rect cell{FIELD_X + sx * SUB_PX, FIELD_Y + sy * SUB_PX, SUB_PX, SUB_PX};
                SDL_SetRenderDrawColor(r, 38, 158, 52, 255);
                SDL_RenderFillRect(r, &cell);
            }
        }

        drawHud(r);
        SDL_RenderPresent(r);
    }

private:
    std::array<SubTile, SUB_GRID * SUB_GRID> grid{};
    Tank player;
    std::vector<Tank> enemies;
    std::vector<Bullet> bullets;
    int stage = 1;
    int score = 0;
    int enemiesTotal = 21;
    int enemiesDefeated = 0;
    int enemiesSpawned = 0;
    float spawnTimer = 0.5f;
    bool shopOpen = false;
    bool gameOver = false;
    bool stageClear = false;

    void loadFallbackMap() {
        static const char* kMap[GRID_TILES] = {
            ".............",
            "..#..#.#..#..",
            "..#..#@#..#..",
            ".##.......##.",
            "....#...#....",
            "~~..#.#.#..~~",
            "%%.##.#.##.%%",
            "....#...#....",
            ".##..###..##.",
            "..#..#.#..#..",
            ".....###.....",
            ".....#B#.....",
            ".....#.#....."
        };
        grid.fill(EMPTY);
        for (int ty = 0; ty < GRID_TILES; ++ty) {
            for (int tx = 0; tx < GRID_TILES; ++tx) {
                SubTile t = EMPTY;
                switch (kMap[ty][tx]) {
                    case '#': t = BRICK; break;
                    case '@': t = STEEL; break;
                    case '~': t = WATER; break;
                    case '%': t = BUSH; break;
                    case 'B': t = BASE; break;
                    default: t = EMPTY; break;
                }
                for (int sy = 0; sy < SUB_PER_TILE; ++sy) {
                    for (int sx = 0; sx < SUB_PER_TILE; ++sx) {
                        setSub(tx * SUB_PER_TILE + sx, ty * SUB_PER_TILE + sy, t);
                    }
                }
            }
        }
    }

    SubTile getSub(int sx, int sy) const {
        if (sx < 0 || sx >= SUB_GRID || sy < 0 || sy >= SUB_GRID) return STEEL;
        return grid[sy * SUB_GRID + sx];
    }

    void setSub(int sx, int sy, SubTile v) {
        if (sx < 0 || sx >= SUB_GRID || sy < 0 || sy >= SUB_GRID) return;
        grid[sy * SUB_GRID + sx] = v;
    }

    bool tankBlocked(float x, float y, float size) const {
        if (x < 0.0f || y < 0.0f || x + size > FIELD_PX || y + size > FIELD_PX) return true;
        int minX = static_cast<int>(x) / SUB_PX;
        int maxX = static_cast<int>(x + size - 0.01f) / SUB_PX;
        int minY = static_cast<int>(y) / SUB_PX;
        int maxY = static_cast<int>(y + size - 0.01f) / SUB_PX;
        for (int sy = minY; sy <= maxY; ++sy) {
            for (int sx = minX; sx <= maxX; ++sx) {
                SubTile t = getSub(sx, sy);
                if (t == BRICK || t == STEEL || t == WATER || t == BASE || t == BASE_DEAD) {
                    return true;
                }
            }
        }
        return false;
    }

    bool moveTank(Tank& t, float dt) {
        Vec2 v = dirVec(t.dir);
        float nx = t.x + v.x * t.speed * dt;
        float ny = t.y + v.y * t.speed * dt;
        if (tankBlocked(nx, ny, t.size)) return false;
        t.x = nx;
        t.y = ny;
        return true;
    }

    void tryFire(Tank& t) {
        if (t.fireCooldown > 0.0f) return;
        Vec2 v = dirVec(t.dir);
        Bullet b;
        b.x = t.x + t.size * 0.5f + v.x * (t.size * 0.5f + 2.0f);
        b.y = t.y + t.size * 0.5f + v.y * (t.size * 0.5f + 2.0f);
        b.dir = t.dir;
        b.speed = (t.tier >= 2) ? 195.0f : 155.0f;
        b.fromPlayer = t.isPlayer;
        b.breaksSteel = (t.tier >= 3);
        bullets.push_back(b);
        t.fireCooldown = t.isPlayer ? 0.28f : 0.75f;
    }

    void spawnEnemy() {
        static const float kSpawnX[3] = {2.0f, 6 * 20.0f + 2.0f, 12 * 20.0f + 2.0f};
        Tank e;
        e.x = kSpawnX[enemiesSpawned % 3];
        e.y = 2.0f;
        e.dir = DOWN;
        e.speed = 46.0f + std::min(stage * 3.0f, 18.0f);
        e.hp = 1;
        e.isPlayer = false;
        enemies.push_back(e);
        ++enemiesSpawned;
    }

    void updateBullets(float dt) {
        for (Bullet& b : bullets) {
            if (!b.alive) continue;
            Vec2 v = dirVec(b.dir);
            b.x += v.x * b.speed * dt;
            b.y += v.y * b.speed * dt;

            if (b.x < 0.0f || b.y < 0.0f || b.x >= FIELD_PX || b.y >= FIELD_PX) {
                b.alive = false;
                continue;
            }

            int sx = static_cast<int>(b.x) / SUB_PX;
            int sy = static_cast<int>(b.y) / SUB_PX;
            SubTile tile = getSub(sx, sy);
            if (tile == BRICK || (tile == STEEL && b.breaksSteel)) {
                setSub(sx, sy, EMPTY);
                b.alive = false;
                continue;
            }
            if (tile == STEEL) {
                b.alive = false;
                continue;
            }
            if (tile == BASE) {
                for (int by = 0; by < SUB_GRID; ++by) {
                    for (int bx = 0; bx < SUB_GRID; ++bx) {
                        if (getSub(bx, by) == BASE) setSub(bx, by, BASE_DEAD);
                    }
                }
                b.alive = false;
                gameOver = true;
                continue;
            }

            if (b.fromPlayer) {
                for (Tank& e : enemies) {
                    if (!e.alive) continue;
                    if (rectsOverlap(b.x - 2, b.y - 2, 4, 4, e.x, e.y, e.size, e.size)) {
                        e.alive = false;
                        b.alive = false;
                        ++enemiesDefeated;
                        score += 100;
                        break;
                    }
                }
            } else if (player.alive &&
                       rectsOverlap(b.x - 2, b.y - 2, 4, 4,
                                    player.x, player.y, player.size, player.size)) {
                b.alive = false;
                player.hp -= 1;
                if (player.hp <= 0) {
                    player.alive = false;
                    gameOver = true;
                }
            }
        }
    }

    void drawTank(SDL_Renderer* r, const Tank& t, uint8_t cr, uint8_t cg, uint8_t cb) const {
        SDL_Rect body{FIELD_X + static_cast<int>(t.x), FIELD_Y + static_cast<int>(t.y),
                      static_cast<int>(t.size), static_cast<int>(t.size)};
        SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
        SDL_RenderFillRect(r, &body);

        Vec2 v = dirVec(t.dir);
        int cx = body.x + body.w / 2;
        int cy = body.y + body.h / 2;
        SDL_Rect barrel{
            cx + static_cast<int>(v.x * 5) - 2,
            cy + static_cast<int>(v.y * 5) - 2,
            4 + static_cast<int>(std::fabs(v.x) * 4),
            4 + static_cast<int>(std::fabs(v.y) * 4)
        };
        SDL_SetRenderDrawColor(r, 40, 40, 40, 255);
        SDL_RenderFillRect(r, &barrel);
    }

    void drawHud(SDL_Renderer* r) const {
        for (int i = 0; i < player.hp; ++i) {
            SDL_Rect heart{16 + i * 16, 24, 12, 12};
            SDL_SetRenderDrawColor(r, 224, 52, 64, 255);
            SDL_RenderFillRect(r, &heart);
        }
        for (int i = 0; i < player.tier; ++i) {
            SDL_Rect pip{16 + i * 16, 48, 12, 6};
            SDL_SetRenderDrawColor(r, 245, 210, 72, 255);
            SDL_RenderFillRect(r, &pip);
        }
        int remaining = enemiesTotal - enemiesDefeated;
        for (int i = 0; i < remaining; ++i) {
            int col = i % 3;
            int row = i / 3;
            SDL_Rect icon{FIELD_X + FIELD_PX + 18 + col * 18, 24 + row * 16, 12, 10};
            SDL_SetRenderDrawColor(r, 210, 78, 52, 255);
            SDL_RenderFillRect(r, &icon);
        }
        if (shopOpen) {
            SDL_Rect box{FIELD_X + 30, FIELD_Y + 95, 200, 70};
            SDL_SetRenderDrawColor(r, 20, 32, 48, 240);
            SDL_RenderFillRect(r, &box);
            SDL_SetRenderDrawColor(r, 242, 202, 56, 255);
            SDL_RenderDrawRect(r, &box);
        }
    }
};

} // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) return 1;

    SDL_Window* window = SDL_CreateWindow(
        "Iron Grid",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCREEN_W,
        SCREEN_H,
        0);
    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (SDL_NumJoysticks() > 0) SDL_JoystickOpen(0);

    IronGridGame game;
    bool held[16]{};
    bool running = true;
    uint32_t lastTicks = SDL_GetTicks();

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
            } else if (e.type == SDL_JOYBUTTONDOWN && e.jbutton.button < 16) {
                held[e.jbutton.button] = true;
                game.handleButtonDown(e.jbutton.button);
            } else if (e.type == SDL_JOYBUTTONUP && e.jbutton.button < 16) {
                held[e.jbutton.button] = false;
            }
        }

        uint32_t now = SDL_GetTicks();
        float dt = std::min((now - lastTicks) / 1000.0f, 0.05f);
        lastTicks = now;

        game.update(dt, held);
        game.render(renderer);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
