// «Фонарщик», глава 1 — оригинальная приключенческая игра для Nintendo Switch
#include <SDL.h>
#include <SDL_ttf.h>
#include <switch.h>
#include <sys/stat.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

static SDL_Renderer* ren;
static TTF_Font* font[3];
struct C { Uint8 r, g, b, a; };
static const C WHITE = {240, 238, 230, 255}, GOLD = {255, 200, 84, 255}, DIM = {130, 126, 150, 255}, BLACK = {6, 5, 12, 255}, RED = {214, 70, 84, 255};
static void box(int x, int y, int w, int h, C c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); SDL_Rect r = {x, y, w, h}; SDL_RenderFillRect(ren, &r); }
static void text(const std::string& s, int x, int y, C c, int size = 0, bool mid = false) {
    if (s.empty()) return;
    SDL_Surface* f = TTF_RenderUTF8_Blended_Wrapped(font[size], s.c_str(), {c.r, c.g, c.b, 255}, 1100);
    if (!f) return;
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren, f);
    SDL_Rect d = {mid ? x - f->w / 2 : x, y, f->w, f->h};
    SDL_RenderCopy(ren, t, nullptr, &d);
    SDL_DestroyTexture(t);
    SDL_FreeSurface(f);
}

// ---------------------------------------------------------------- музыка (синтезатор)
// буквы - ноты двух октав, '-' тянет ноту, '.' пауза
struct Song { const char *lead, *bass; int step; };
static const Song SONGS[5] = {
    {"h-j-m---l-j-h---f-h-j---h-------h-j-m---o-m-l---j-h-f---h-------", "a-------f-------d-------e-------", 9000},
    {"a.c.e-c.h-e-c---a.c.e-c.f-e-c---a.c.e-h.j-h-e---f-e-c-b.a-------", "a---e---f---c---a---e---d---e---", 6500},
    {"hhj.hhm.hhj.l-j.hhj.hhm.ooml.j--", "a.aa.aa.f.ff.ff.d.dd.dd.e.ee.ee.", 4200},
    {"m-l-j-m-o---m-l-j-h-j---l-------h.h.m.o.q-o-m---l-j-l---m-------", "a.ha.ha.f.mf.mf.d.kd.kd.e.le.le.", 3600},
    {"e---h---j---m-------l---j---h-----------", "a-------f-------c-------g-------", 12000},
};
static int song = 0, blip = 0;
static float note(char c) {
    static const int semi[7] = {0, 2, 3, 5, 7, 8, 10}; // ля минор
    int i = c - 'a';
    return 220.0f * std::pow(2.0f, (i / 7 * 12 + semi[i % 7]) / 12.0f);
}
static void mix(void*, Uint8* out, int len) {
    static int cur = -1, pos = 0;
    static float p1 = 0, p2 = 0, f1 = 0, f2 = 0, e1 = 0, e2 = 0;
    Sint16* o = (Sint16*)out;
    if (cur != song) { cur = song; pos = 0; f1 = f2 = 0; }
    const Song& s = SONGS[cur];
    int nl = (int)std::string(s.lead).size(), nb = (int)std::string(s.bass).size();
    for (int i = 0; i < len / 2; i++, pos++) {
        if (pos % s.step == 0) {
            char a = s.lead[(pos / s.step) % nl], b = s.bass[(pos / (s.step * 2)) % nb];
            if (a == '.') f1 = 0; else if (a != '-') { f1 = note(a); e1 = 1; }
            if (b == '.') f2 = 0; else if (b != '-' && pos % (s.step * 2) == 0) { f2 = note(b) / 2; e2 = 1; }
        }
        p1 = std::fmod(p1 + f1 / 32000, 1.0f);
        p2 = std::fmod(p2 + f2 / 32000, 1.0f);
        float v = f1 ? (std::fabs(p1 * 4 - 2) - 1) * e1 * 0.6f + (p1 < 0.5f ? 0.12f : -0.12f) * e1 : 0;
        if (f2) v += (std::fabs(p2 * 4 - 2) - 1) * e2 * 0.7f;
        e1 *= 0.99988f; e2 *= 0.99993f;
        if (blip > 0) { blip--; v += (blip / 40) % 2 ? 0.25f : -0.25f; }
        o[i] = (Sint16)(std::max(-1.0f, std::min(1.0f, v)) * 7000);
    }
}

// ---------------------------------------------------------------- спрайты
static C pal(char c) {
    switch (c) {
        case 'k': return {20, 16, 30, 255};  case 'w': return WHITE;
        case 'y': return GOLD;               case 's': return {236, 188, 150, 255};
        case 'b': return {64, 78, 140, 255}; case 'r': return {168, 58, 72, 255};
        case 'g': return {140, 134, 160, 255}; case 'v': return {96, 62, 128, 255};
        case 'o': return {214, 120, 52, 255};  case 'c': return {110, 200, 200, 255};
    }
    return {0, 0, 0, 0};
}
static const char* HERO[14] = {"....rrrr....","...rrrrrr...","..rrrrrrrr..","..ksssssk...","..sksssks...","..sssssss...","...sssss....","..oooooo....",".bbbbbbbb.g.",".sbbbbbbsgg.","..bbbbbb.yy.","..bbbbbb.yy.","..kk..kk....","..kk..kk...."};
static const char* MOTH[14] = {"..g......g..","...g....g...","....g..g....","ww..kkkk..ww","wwwkyykyykww",".wwkyykyykw.","wwwwkkkkwwww","wcwwwwwwwwcw",".wwwwggwwww.","..wwwggwww..","...w.gg.w...",".....gg.....","............","............"};
static const char* OLD[14] = {"...gggg.....","..gggggg....",".gggggggg...","..sssssg....","..skssks....","..wwwwww....",".wwwwwwww...","vvwwwwwwvv..","vvvwwwwvvv..","svvvwwvvvs..",".vvvvvvvv...",".vvvvvvvv...",".vvvvvvvvv..","..kk..kk...."};
static const char* SHADE[14] = {"............","....vvvv....","..vvvvvvvv..",".vvvvvvvvvv.",".vwwvvvvwwv.",".vwkvvvvkwv.","vvvvvvvvvvvv","vvvvkkkkvvvv","vvvvvvvvvvvv","vvvvvvvvvvvv",".vvvvvvvvvv.",".vv.vvvv.vv.",".v...vv...v.","............"};
static const char* BELL[14] = {".....yy.....","....yyyy....","...oooooo...","..oooooooo..","..okkookko..","..okyookyo..",".oooooooooo.",".oookkkkooo.",".ooowkwkooo.","oooooooooooo","oooooooooooo","yyyyyyyyyyyy",".....kk.....","....kkkk...."};
static void sprite(const char* const* s, int x, int y, int k = 1) {
    for (int r = 0; r < 14; r++)
        for (int c = 0; s[r][c]; c++) {
            C col = pal(s[r][c]);
            if (col.a) box(x + c * k, y + r * k, k, k, col);
        }
}

// ---------------------------------------------------------------- состояние и диалоги
enum Screen { TITLE, WORLD, TALK_BOX, BATTLE, ENDING };
struct Line { const char* who; const char* what; };
static Screen screen = TITLE;
static std::vector<Line> lines;
static size_t lineAt = 0, shown = 0;
static std::function<void()> after;
static void say(std::vector<Line> l, std::function<void()> then = nullptr) {
    lines = l; lineAt = shown = 0; after = then; screen = TALK_BOX;
}
// сохраняемое: комната, исходы боёв (0 не было, 1 отпущен, 2 погашен), флаги
static int room = 0, foe1 = 0, foe2 = 0, met = 0, puzzle = 0, hp = 20;
static float px = 60, py = 90;
static const char* SAVE = "sdmc:/switch/fonar/save.txt";
static void save() {
    mkdir("sdmc:/switch", 0777); mkdir("sdmc:/switch/fonar", 0777);
    FILE* f = fopen(SAVE, "w");
    if (f) { fprintf(f, "%d %d %d %d %d", room, foe1, foe2, met, puzzle); fclose(f); }
}
static bool load() {
    FILE* f = fopen(SAVE, "r");
    if (!f) return false;
    bool ok = fscanf(f, "%d %d %d %d %d", &room, &foe1, &foe2, &met, &puzzle) == 5 && room >= 0 && room < 5;
    fclose(f);
    return ok;
}

// ---------------------------------------------------------------- мир
// # стена, M O персонажи, E B враги, 1 2 3 фонари загадки, S фонарь сохранения, K книга
static const char* ROOMS[5][11] = {
    {"####################","####################","####...........#####","###......K......####","###..............###","###...M.............","###..............###","###.............####","####...........#####","####################","####################"},
    {"####################","####################","##..####....####..##","#....##..O...##....#","#..................#","....................","#..................#","#....##......##....#","##..####....####..##","####################","####################"},
    {"####################","########....########","######........######","####............####","##................##","...........E........","##................##","####............####","######........######","########....########","####################"},
    {"####################","####################","##................##","##...1....2....3..##","##................##","....................","##................##","##.......K........##","##................##","####################","####################"},
    {"####################","######........######","####............####","###..............###","##................##","....S.........B...##","##................##","###..............###","####............####","######........######","####################"},
};
static int lit[3], litN = 0;
static char tile(int x, int y) { return x < 0 || x > 19 || y < 0 || y > 10 ? '#' : ROOMS[room][y][x]; }
static bool gone(char c) { return (c == 'E' && foe1) || (c == 'B' && foe2); }
static bool solid(float x, float y) {
    if (x < 0 || x >= 320) return false;
    char c = tile((int)x / 16, (int)y / 16);
    return c != '.' && !gone(c);
}

// ---------------------------------------------------------------- бой
struct Foe {
    const char* name; const char* const* art; int hp, dmg;
    const char* intro; const char* acts[3]; const char* replies[3]; int order[3];
};
static const Foe FOES[2] = {
    {"Комок Сумрака", SHADE, 30, 3, "Он дрожит и прячет глаза от фонаря.",
     {"Прикрыть фонарь", "Спросить имя", "Напеть мотив"},
     {"Ты прячешь свет в ладонях. Комок перестаёт щуриться.", "Он долго вспоминает... «Был кем-то. Ждал у окна».", "Он тихо подхватывает мелодию. Дрожь проходит."}, {0, 1, 2}},
    {"Звонарь", BELL, 70, 4, "«ТРИДЦАТЬ НОЧЕЙ Я ЗВОНЮ. НИКТО НЕ ПРИШЁЛ».",
     {"Ударить в такт", "Признаться в страхе", "Показать фонарь"},
     {"Ты отбиваешь ритм по перилам. Он слышит, что не один.", "«Мне тоже страшно в темноте». Колокол гудит тише.", "Тёплый свет ложится на медь. «Ты... пришёл?»"}, {1, 0, 2}},
};
enum Phase { CHOOSE, ACT, STRIKE, MESSAGE, DODGE };
struct Shot { float x, y, vx, vy; };
static int who = 0, ehp, calm = 0, sel = 0, timer = 0, inv = 0, turn = 0, tonics = 2;
static Phase phase, next;
static std::string msg;
static std::vector<Shot> shots;
static float fx, fy, marker;
static void tell(const std::string& m, Phase n) { msg = m; phase = MESSAGE; next = n; sel = 0; }
static void startBattle(int i) {
    who = i; ehp = FOES[i].hp; calm = turn = sel = 0; tonics = 2; hp = 20;
    screen = BATTLE; song = i ? 3 : 2;
    tell(FOES[i].intro, CHOOSE);
}
static void finishBattle(int result) {
    (who ? foe2 : foe1) = result;
    screen = WORLD; song = 1; hp = 20;
    save();
    if (!who) {
        if (result == 1) say({{"Комок", "Спасибо... Если увидишь Звонаря, не бей первым. Он просто долго был один."}, {"Пыля", "Ты его слышал? Запомни это."}});
        else say({{"", "Тень гаснет. На полу остаётся детская варежка."}, {"Пыля", "...Идём. Только не смотри на меня так, будто это пустяк."}});
        return;
    }
    song = 4;
    if (result == 1) say({{"Звонарь", "Я звонил, чтобы она нашла дорогу домой. Хозяйка Башни. Та, что забрала все огни."}, {"Пыля", "Забрала?! Фонарщик, это же твой учитель носил такой ключ..."}, {"Звонарь", "Возьми язычок колокола. Наверху он тебе пригодится."}}, [] { screen = ENDING; });
    else say({{"", "Колокол раскалывается. Внутри лежит письмо: «Жди меня и звони. Я вернусь»."}, {"", "Почерк тебе знаком. Это почерк твоего учителя."}}, [] { screen = ENDING; });
}

static void interact(char c, int tx) {
    if (c == 'M') {
        say({{"Пыля", "Проснулся! Тридцать ночей без единого огня, а ты дрыхнешь."}, {"Пыля", "Я мотылёк. Мне без света - никак. А ты, выходит, последний фонарщик."}, {"Пыля", "Стиком ходи, A - говори и зажигай. Выход справа. Книгу на столе тоже глянь."}});
        met |= 1;
    } else if (c == 'O') {
        say({{"Дед Мирон", "Огонёк? Живой? Садись, дай погреться старым глазам."}, {"Дед Мирон", "Твой учитель ушёл на Башню в первую тёмную ночь. Один. Ключ унёс с собой."}, {"Дед Мирон", "Дальше по дороге бродят тени. Это не чудища, это те, кто слишком долго сидел без света."}, {"Дед Мирон", "Можно их погасить. А можно выслушать. Выбирать тебе, не мне."}});
    } else if (c == 'K') {
        if (room == 0) say({{"Дневник учителя", "«Огонь не прогоняет тьму. Он даёт разглядеть того, кто в ней стоит»."}, {"", "Последняя страница вырвана."}});
        else say({{"Табличка", "«Сперва зажги сердце улицы. Потом тот, что встречает рассвет. Последним - тот, что провожает закат»."}, {"", "На карте рядом: восток справа, запад слева."}});
    } else if (c == 'E') {
        say({{"", "Что-то тёмное преграждает дорогу."}, {"Пыля", "Спокойно. Ударить - быстро. Заговорить - дольше. Решай."}}, [] { startBattle(0); });
    } else if (c == 'B') {
        say({{"", "Звон такой, что дрожит пламя."}, {"Звонарь", "ЕЩЁ ОДИН ПРИШЁЛ ЗАБРАТЬ СВЕТ?"}}, [] { startBattle(1); });
    } else if (c == 'S') {
        save();
        say({{"", "Ты зажигаешь старый фонарь. Тепло разливается по пальцам. (Игра сохранена)"}});
    } else if (c >= '1' && c <= '3' && !puzzle) {
        int n = c - '1';
        static const int want[3] = {1, 2, 0};
        for (int i = 0; i < litN; i++) if (lit[i] == n) return;
        if (want[litN] != n) { litN = 0; say({{"", "Пламя шипит, и все фонари гаснут. Порядок был другим."}}); return; }
        lit[litN++] = n;
        blip = 2000;
        if (litN == 3) { puzzle = 1; save(); say({{"", "Три огня горят ровно. Решётка в конце улицы поднимается."}, {"Пыля", "Ха! А ты не совсем безнадёжный."}}); }
    }
    (void)tx;
}

static void worldStep(float ix, float iy, bool a) {
    for (int i = 0; i < 2; i++) {
        float nx = px + (i ? 0 : ix * 1.4f), ny = py + (i ? iy * 1.4f : 0);
        if (!solid(nx - 5, ny + 2) && !solid(nx + 5, ny + 2) && !solid(nx - 5, ny + 7) && !solid(nx + 5, ny + 7)) px = nx, py = ny;
    }
    if (px > 318) {
        bool closed = (room == 2 && !foe1) || (room == 3 && !puzzle);
        if (closed) { px = 316; say({{"", room == 3 ? "Решётка заперта. Фонари на этой улице связаны с ней." : "Тень не пускает дальше."}}); }
        else if (room < 4) { room++; px = 6; litN = 0; save(); }
        else px = 316;
    }
    if (px < 2) { if (room > 0) { room--; px = 312; litN = 0; } else px = 4; }
    if (!a) return;
    int cx = (int)px / 16, cy = (int)py / 16;
    for (int y = cy - 1; y <= cy + 1; y++)
        for (int x = cx - 1; x <= cx + 1; x++) {
            char c = tile(x, y);
            if (c != '.' && c != '#' && !gone(c)) { interact(c, x); return; }
        }
}

static void hurt() {
    hp -= FOES[who].dmg; inv = 45; blip = 1500;
    if (hp <= 0) say({{"", "Пламя почти погасло..."}, {"Пыля", "Эй! Не смей! Вставай, у нас ещё целая ночь."}}, [] { startBattle(who); });
}
static void battleStep(float ix, float iy, bool a, int nav) {
    const Foe& f = FOES[who];
    if (phase == CHOOSE) {
        int n = 4;
        sel = (sel + nav + n) % n;
        if (!a) return;
        if (sel == 0) { phase = STRIKE; marker = 0; }
        else if (sel == 1) { phase = ACT; sel = 0; }
        else if (sel == 2) {
            if (tonics) { tonics--; hp = std::min(20, hp + 10); tell("Ты подливаешь масла в фонарь. +10 огня.", DODGE); }
            else tell("Масло кончилось.", CHOOSE);
        } else if (calm >= 3) finishBattle(1);
        else tell("Пока он не готов отпустить свою темноту.", DODGE);
    } else if (phase == ACT) {
        sel = (sel + nav + 3) % 3;
        if (!a) return;
        if (calm < 3 && f.order[calm] == sel) { calm++; tell(f.replies[sel], DODGE); }
        else tell(calm >= 3 ? "Он уже спокоен. Можно отпустить." : "Он отворачивается. Кажется, сейчас нужно другое.", DODGE);
    } else if (phase == STRIKE) {
        marker += 4.5f + who;
        if (a || marker > 200) {
            int d = marker > 200 ? 0 : std::max(0, 16 - (int)std::fabs(marker - 100) / 6);
            ehp -= d; blip = 900;
            if (ehp <= 0) { finishBattle(2); return; }
            tell(d ? "Вспышка обжигает тень! Урон: " + std::to_string(d) : std::string("Мимо."), DODGE);
        }
    } else if (phase == MESSAGE) {
        if (!a) return;
        phase = next; sel = 0;
        if (phase == DODGE) { timer = 420; fx = 160; fy = 116; shots.clear(); turn++; inv = 30; }
    } else {
        fx = std::max(104.0f, std::min(216.0f, fx + ix * 1.8f));
        fy = std::max(84.0f, std::min(148.0f, fy + iy * 1.8f));
        int kind = (turn + who) % 3, gap = calm >= 2 ? 6 : 0;
        if (timer > 60) {
            if (kind == 0 && timer % (12 - who * 3 + gap) == 0) shots.push_back({104.0f + std::rand() % 112, 82, 0, 1.2f + who * 0.4f});
            if (kind == 1 && timer % (50 - who * 8 + gap * 3) == 0) { // кольцо с просветом
                int hole = std::rand() % 14;
                for (int i = 0; i < 14; i++)
                    if (i != hole && i != (hole + 1) % 14) shots.push_back({160 + std::cos(i * 0.449f) * 80, 116 + std::sin(i * 0.449f) * 80, -std::cos(i * 0.449f), -std::sin(i * 0.449f)});
            }
            if (kind == 2 && timer % (45 + gap * 3) == 0) { // волна сбоку с проходом
                int hole = 1 + std::rand() % 4;
                bool left = std::rand() % 2;
                for (int i = 0; i < 8; i++)
                    if (i != hole && i != hole + 1) shots.push_back({left ? 100.0f : 220.0f, 86.0f + i * 9, left ? 1.3f : -1.3f, 0});
            }
        }
        for (auto& s : shots) {
            s.x += s.vx; s.y += s.vy;
            if (inv == 0 && std::fabs(s.x - fx) < 4 && std::fabs(s.y - fy) < 4) { hurt(); if (screen != BATTLE) return; }
        }
        if (inv > 0) inv--;
        if (--timer <= 0) { phase = CHOOSE; sel = 0; msg = calm >= 3 ? std::string(f.name) + " затих и ждёт." : f.intro; }
    }
}

// ---------------------------------------------------------------- отрисовка
static SDL_Texture *pix, *dark;
static void makeDarkness() { // круг света вокруг героя
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 640, 360, 32, SDL_PIXELFORMAT_ARGB8888);
    for (int y = 0; y < 360; y++) {
        Uint32* row = (Uint32*)((Uint8*)s->pixels + y * s->pitch);
        for (int x = 0; x < 640; x++) {
            float d = std::sqrt((float)((x - 320) * (x - 320) + (y - 180) * (y - 180)));
            int a = (int)std::max(0.0f, std::min(235.0f, (d - 34) * 3.4f));
            row[x] = ((Uint32)(a / 24 * 24) << 24) | 0x05030C;
        }
    }
    dark = SDL_CreateTextureFromSurface(ren, s);
    SDL_SetTextureBlendMode(dark, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(s);
}
static void drawRoom(int frame) {
    static const C floors[5] = {{74, 50, 52, 255}, {52, 56, 84, 255}, {40, 66, 66, 255}, {66, 54, 80, 255}, {76, 60, 44, 255}};
    C fl = floors[room], wall = {(Uint8)(fl.r / 2), (Uint8)(fl.g / 2), (Uint8)(fl.b / 2), 255};
    for (int y = 0; y < 11; y++)
        for (int x = 0; x < 20; x++) {
            char c = tile(x, y);
            int X = x * 16, Y = y * 16;
            if (c == '#') { box(X, Y, 16, 16, wall); box(X, Y + 7, 16, 1, BLACK); box(X + (y % 2 ? 4 : 11), Y, 1, 7, BLACK); continue; }
            box(X, Y, 16, 16, fl);
            if ((x * 7 + y * 13) % 5 == 0) box(X + (x * 5) % 13, Y + (y * 11) % 13, 2, 2, wall);
            int bob = (int)(std::sin(frame * 0.05f + x) * 1.6f);
            if (c == 'M') sprite(MOTH, X + 2, Y - 2 + bob * 2);
            if (c == 'O') sprite(OLD, X + 2, Y);
            if (c == 'E' && !foe1) sprite(SHADE, X + 2, Y + bob);
            if (c == 'B' && !foe2) sprite(BELL, X - 4, Y - 10 + bob, 2);
            if (c == 'K') { box(X + 2, Y + 5, 12, 8, {120, 80, 50, 255}); box(X + 4, Y + 6, 8, 4, WHITE); }
            if (c == 'S' || (c >= '1' && c <= '3')) {
                bool on = c == 'S' || puzzle;
                for (int i = 0; i < litN; i++) on |= lit[i] == c - '1';
                box(X + 7, Y - 2, 2, 16, DIM); box(X + 4, Y - 8, 8, 8, BLACK);
                box(X + 5, Y - 7, 6, 6, on ? GOLD : C{50, 50, 66, 255});
                if (on) box(X - 2 - bob, Y - 14 - bob, 20 + bob * 2, 20 + bob * 2, {255, 190, 80, 40});
            }
        }
    sprite(HERO, (int)px - 6, (int)py - 7 + ((int)(px + py) / 6 % 2));
    SDL_Rect d = {(int)px - 320, (int)py - 180, 640, 360};
    SDL_RenderCopy(ren, dark, nullptr, &d);
    for (int i = 0; i < 14; i++) // пылинки
        box((i * 71 + frame / 3) % 320, (int)(i * 37 + std::sin(frame * 0.02f + i) * 9 + 180) % 176, 1, 1, {255, 220, 150, 130});
}

int main(int, char**) {
    romfsInit();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0 || TTF_Init() != 0) return 1;
    SDL_Window* win = SDL_CreateWindow("Lamplighter", 0, 0, 1280, 720, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    pix = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 320, 180);
    const int sizes[3] = {30, 40, 84};
    for (int i = 0; i < 3; i++) font[i] = TTF_OpenFont("romfs:/DejaVuSans.ttf", sizes[i]);
    if (!ren || !pix || !font[0] || !font[1] || !font[2]) return 1;
    makeDarkness();
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = 32000; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 1024; want.callback = mix;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);

    int frame = 0, menu = 0, stick = 0;
    bool quit = false;
    while (!quit && appletMainLoop()) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) quit = true;
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad), held = padGetButtons(&pad);
        HidAnalogStickState s = padGetStickPos(&pad, 0);
        float ix = s.x / 32767.0f, iy = -s.y / 32767.0f;
        if (std::fabs(ix) < 0.25f) ix = 0;
        if (std::fabs(iy) < 0.25f) iy = 0;
        if (held & HidNpadButton_Left) ix = -1;
        if (held & HidNpadButton_Right) ix = 1;
        if (held & HidNpadButton_Up) iy = -1;
        if (held & HidNpadButton_Down) iy = 1;
        int dir = ix > 0.5f || iy > 0.5f ? 1 : ix < -0.5f || iy < -0.5f ? -1 : 0;
        int nav = dir != stick ? dir : 0;
        stick = dir;
        bool a = down & HidNpadButton_A;
        if (down & HidNpadButton_Plus) quit = true;
        frame++;

        if (screen == TITLE) {
            menu = (menu + nav + 2) % 2;
            if (a) {
                if (menu == 1 && load()) { screen = WORLD; song = 1; px = 24; py = 90; }
                else {
                    room = foe1 = foe2 = met = puzzle = litN = 0; px = 80; py = 96; song = 1;
                    say({{"", "Тридцать ночей назад в городе погасли все огни."}, {"", "Все, кроме одного. Того, что в твоём фонаре."}});
                }
            }
        } else if (screen == WORLD) worldStep(ix, iy, a);
        else if (screen == TALK_BOX) {
            std::string full = lines[lineAt].what;
            if (shown < full.size()) {
                shown += 2; // кириллица: два байта на букву
                while (shown < full.size() && (full[shown] & 0xC0) == 0x80) shown++;
                if (frame % 4 == 0) blip = 320;
                if (a) shown = full.size();
            } else if (a) {
                shown = 0;
                if (++lineAt >= lines.size()) {
                    screen = WORLD;
                    auto then = after;
                    after = nullptr;
                    if (then) then();
                }
            }
        } else if (screen == BATTLE) battleStep(ix, iy, a, nav);
        else if (a) { screen = TITLE; song = 0; }

        // сцена в низком разрешении
        SDL_SetRenderTarget(ren, pix);
        box(0, 0, 320, 180, BLACK);
        bool fight = screen == BATTLE;
        if (screen == TITLE || screen == ENDING) {
            for (int i = 0; i < 60; i++) box((i * 83) % 320, (i * 47) % 120, 1, 1, {255, 240, 200, (Uint8)(90 + 90 * std::sin(frame * 0.03f + i))});
            for (int i = 0; i < 16; i++) box(i * 21, 150 - (i * 29) % 46, 18, 60, {20, 16, 38, 255});
            box(248, 46, 24, 130, {14, 12, 28, 255});
            box(256, 56, 8, 8, {255, 200, 90, (Uint8)(120 + 100 * std::sin(frame * 0.02f))});
            sprite(HERO, 40, 122, 2);
            sprite(MOTH, 72 + (int)(std::sin(frame * 0.03f) * 6), 104 + (int)(std::sin(frame * 0.07f) * 4));
        } else if (!fight) drawRoom(frame);
        else {
            sprite(FOES[who].art, 136, 18 + (int)(std::sin(frame * 0.06f) * 3), 4);
            if (phase == DODGE) {
                box(98, 78, 124, 76, WHITE); box(100, 80, 120, 72, BLACK);
                for (auto& b : shots) box((int)b.x - 2, (int)b.y - 2, 4, 4, who ? GOLD : C{170, 120, 220, 255});
                if (inv / 4 % 2 == 0) { box((int)fx - 2, (int)fy - 2, 5, 5, {255, 150, 40, 255}); box((int)fx - 1, (int)fy - 4, 3, 3, GOLD); }
            }
            if (phase == STRIKE) { box(60, 110, 200, 16, {60, 50, 80, 255}); box(150, 110, 20, 16, GOLD); box(60 + (int)marker, 106, 3, 24, WHITE); }
        }
        SDL_SetRenderTarget(ren, nullptr);
        SDL_RenderCopy(ren, pix, nullptr, nullptr);

        // текст в полном разрешении
        if (screen == TITLE) {
            text("ФОНАРЩИК", 640, 90, GOLD, 2, true);
            text("Глава 1. Тридцатая ночь", 640, 200, DIM, 0, true);
            text("Новая игра", 640, 300, menu == 0 ? GOLD : WHITE, 1, true);
            text("Продолжить", 640, 370, menu == 1 ? GOLD : WHITE, 1, true);
        } else if (screen == TALK_BOX) {
            box(40, 490, 1200, 210, WHITE); box(46, 496, 1188, 198, BLACK);
            text(lines[lineAt].who, 80, 510, GOLD);
            text(std::string(lines[lineAt].what).substr(0, shown), 80, 560, WHITE);
        } else if (fight) {
            text(FOES[who].name, 40, 24, WHITE, 1);
            text("Тьма: " + std::to_string(std::max(0, ehp)), 40, 80, DIM);
            text(std::string("Доверие: ") + std::string(calm, '*') + std::string(3 - calm, '-'), 40, 120, calm >= 3 ? GOLD : DIM);
            text("Огонь", 40, 640, WHITE);
            box(170, 642, 300, 30, RED); box(170, 642, 15 * std::max(0, hp), 30, GOLD);
            text(std::to_string(std::max(0, hp)) + " / 20", 490, 640, WHITE);
            if (phase == CHOOSE || phase == ACT) {
                if (phase == CHOOSE) text(msg, 640, 460, WHITE, 0, true);
                const char* main4[4] = {"Вспышка", "Поговорить", "Масло", "Отпустить"};
                int n = phase == CHOOSE ? 4 : 3, w = 1200 / n;
                for (int i = 0; i < n; i++) {
                    box(40 + i * w + 8, 540, w - 16, 70, i == sel ? GOLD : DIM);
                    box(40 + i * w + 12, 544, w - 24, 62, BLACK);
                    text(phase == CHOOSE ? main4[i] : FOES[who].acts[i], 40 + i * w + w / 2, 558, i == sel ? GOLD : WHITE, 0, true);
                }
            } else if (phase == MESSAGE) text(msg + "   [A]", 640, 510, WHITE, 0, true);
        } else if (screen == ENDING) {
            int kind = (foe1 == 1) + (foe2 == 1);
            text("Конец первой главы", 640, 110, GOLD, 1, true);
            text(kind == 2 ? "Свет, который слушает" : kind == 1 ? "Мерцающий свет" : "Холодный свет", 640, 200, WHITE, 2, true);
            text("На вершине Башни зажглось одно окно.", 640, 340, DIM, 0, true);
            text("A - в главное меню", 640, 640, DIM, 0, true);
        }
        SDL_RenderPresent(ren);
    }
    if (audio) SDL_CloseAudioDevice(audio);
    TTF_Quit();
    SDL_Quit();
    romfsExit();
    return 0;
}
