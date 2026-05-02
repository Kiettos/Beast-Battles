//  - Replace any placeholder visuals with your images later by wiring into AssetHub.

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <array>
#include <vector>
#include <random>
#include <memory>
#include <map>
#include <deque>
#include <functional>
#include <cmath>
#include <chrono>
#include <algorithm>

using namespace std;

static mt19937& rng() { // mt19937 để sinh số ngẫu nhiên
    static mt19937 gen{random_device{}()}; //static để đảm bảo chỉ khởi tạo một lần (lần gọi thứ 2 không khởi tạo lại)
    return gen;
} 

static int irand(int a, int b) { // sinh số ngẫu n nhiên trong đoạn [a, b]
    uniform_int_distribution<int> d(a,b); // phân phối xác xuất rời rạc đều
    return d(rng()); // trả về 1 số ngẫu nhiên
}

static float frand(float a, float b) { // như irand nhưng với số thực [a, b)
    uniform_real_distribution<float> d(a,b);
    return d(rng());
}

// Singleton Pattern for Config
class Config {
private:
    Config()=default; // không cho phép khởi tạo bên ngoài
public:
    static Config& I(){ 
        static Config inst; 
        return inst; 
    } // lần đầu gọi tạo 1 biến tĩnh instance, lần sau trả về instance đó
    const int winW = 1300, winH = 900;
    const int mapCells = 10; // 10x10
    const int cell = 90; // 90 px
    const int mapSize = 900; // 900x900
    const int sideW = 400; // panel bên phải
    const sf::Vector2f mapOffset{0.f,0.f}; // vị trí bản đồ 10x10
    const sf::Vector2f sideOffset{900.f,0.f}; // vị trí panel bên phải

    const sf::Vector2f btnStartPos{500.f,250.f};
    const sf::Vector2f btnExitPos {500.f,360.f};
    const sf::Vector2f btnSize{300.f,90.f};
};

// Singleton Pattern for AudioHub
class AudioHub {
private:
    map<uint64_t, shared_ptr<sf::SoundBuffer>> cache;
    AudioHub()=default;
public:
    static AudioHub& I(){ 
        static AudioHub a; 
        return a; 
    }

    const sf::SoundBuffer& tone(float hz, float ms, float volume = 1.f, bool square=false){ // tạo âm thanh hình sin (false) hoặc vuông (true)
        // cache key
        uint64_t key = ((uint64_t)(hz*10)) ^ (((uint64_t)ms)<<20) ^ (square?0x9e3779b97f4a7c15ULL:0ULL);
        auto it = cache.find(key);
        if(it!=cache.end()) return *it->second; // tránh tạo lại âm thanh đã có
        const int sampleRate=44100; // 44.1 kHz
        int count = (int)(sampleRate * (ms/1000.f)); // số mẫu cần tạo = tần số mẫu * thời gian (giây)
        unique_ptr<int16_t[]> samples(new int16_t[count]); // mảng mẫu âm thanh
        double amp = 30000.0 * volume; // biên độ âm thanh (từ -32768 đến 32767)
        double phaseInc = 2.0*3.14159265358979323846*hz / sampleRate; // góc tăng dần mỗi mẫu
        double phase=0.0;
        for(int i=0;i<count;i++){
            double s = square ? (sin(phase) > 0 ? 1.0 : -1.0) : sin(phase); // nếu square==true thì thay sóng sin bằng sóng vuông (+1 hoặc -1)
            samples[i] = (int16_t)(amp * s);
            phase += phaseInc;
        }
        auto buf = make_shared<sf::SoundBuffer>(); // dùng shared_ptr để quản lý vòng đời buffer
        //buf->loadFromSamples(samples.get(), count, 1, sampleRate, { sf::SoundChannel::FrontCenter });
        if (!buf->loadFromSamples(samples.get(), count, 1, sampleRate, { sf::SoundChannel::FrontCenter })) {
            throw std::runtime_error("Failed to load audio samples");
        }
        cache[key] = buf; // lưu vào cache để tái sử dụng
        return *buf;
    }

    sf::Sound makeSound(const sf::SoundBuffer& b){
        return sf::Sound(b);
    }

    sf::Sound sTick(){ // âm thanh tick
        return makeSound(tone(1000.f, 60.f, 0.6f, true)); 
    }

    sf::Sound sAttack(){ // âm thanh tấn công
        return makeSound(tone(220.f, 200.f, 0.9f, true)); 
    }

    sf::Sound sHurt(){ // âm thanh bị thương
        return makeSound(tone(440.f, 220.f, 0.9f, false)); 
    }

    sf::Sound sShrink(){ // âm thanh thu nhỏ
        return makeSound(tone(160.f, 600.f, 0.9f, true)); 
    }

    sf::Sound sWin(){ // âm thanh chiến thắng
        return makeSound(tone(880.f, 1000.f, 0.9f, false)); 
    }
};

struct SevenSegment {
    static void drawDigit(sf::RenderTarget& rt, int digit, sf::FloatRect box, sf::Color col){
        // 7 segments: a b c d e f g
        static const int segs[10][7] = {
            {1,1,1,1,1,1,0}, //0
            {0,1,1,0,0,0,0}, //1
            {1,1,0,1,1,0,1}, //2
            {1,1,1,1,0,0,1}, //3
            {0,1,1,0,0,1,1}, //4
            {1,0,1,1,0,1,1}, //5
            {1,0,1,1,1,1,1}, //6
            {1,1,1,0,0,0,0}, //7
            {1,1,1,1,1,1,1}, //8
            {1,1,1,1,0,1,1}  //9
        };
        float w = box.size.x, h = box.size.y; 
        float t = min(w,h)*0.08f; // độ dày nét
        sf::Vector2f p(box.position.x, box.position.y); // góc trên bên trái
        auto rect = [&](float x,float y,float rw,float rh){ 
            sf::RectangleShape r({rw,rh});
            r.setPosition(p+sf::Vector2f{x,y});
            r.setFillColor(col); rt.draw(r); 
        };
        // positions
        // a (top)
        if(segs[digit][0]) rect(t,0,w-2*t,t);
        // b (top-right)
        if(segs[digit][1]) rect(w-t, t, t, h/2 - t);
        // c (bottom-right)
        if(segs[digit][2]) rect(w-t, h/2, t, h/2 - t);
        // d (bottom)
        if(segs[digit][3]) rect(t,h-t,w-2*t,t);
        // e (bottom-left)
        if(segs[digit][4]) rect(0,h/2, t, h/2 - t);
        // f (top-left)
        if(segs[digit][5]) rect(0,t, t, h/2 - t);
        // g (middle)
        if(segs[digit][6]) rect(t, h/2 - t/2, w-2*t, t);
    }

    static void drawNumber(sf::RenderTarget& rt, int value, sf::FloatRect box, sf::Color col){
        string s = to_string(max(0,value));
        float dW = box.size.x / (float)s.size();
        for(size_t i=0;i<s.size();++i){
            int d = s[i]-'0';
            drawDigit(rt, d,
                sf::FloatRect(
                    sf::Vector2f(box.position.x + i*dW, box.position.y),
                    sf::Vector2f(dW, box.size.y)
                ),
                col);
        }
    }
};

enum class ClassType { BlackWolf, GreyWolf, Bear, Tiger };

struct Stats { int hp; int dmg; int baseSpeed; };

static Stats baseStats(ClassType t){
    switch(t){
        case ClassType::BlackWolf: return {4,2,1};
        case ClassType::GreyWolf:  return {4,2,1};
        case ClassType::Bear:      return {8,4,1};
        case ClassType::Tiger:     return {6,3,1};
    }
    return {1,1,1};
}

struct Action {
    enum Type { None, MoveUp, MoveDown, MoveLeft, MoveRight, Attack, Skill } type = None;
};

struct CharacterModel {
    ClassType type;
    int id;
    int x, y; // vị trí
    int hp;
    int dmg;
    int speed;
    int tigerSkillLeft = 2;
    bool alive = true;
    bool wolfRespawnToken = false;
    bool bearSpeedUp = false;
    int movesSinceReset = 0;
    bool hasActed = false;

    Action planned;

    sf::Vector2i plannedDir{0,0};

    CharacterModel(ClassType t,int id_,int gx,int gy): type(t), id(id_), x(gx), y(gy) {
        auto s = baseStats(t); 
        hp=s.hp; 
        dmg=s.dmg; 
        speed=s.baseSpeed; 
        planned.type=Action::None; 
    }
};

struct MapModel {
    int N = Config::I().mapCells;
    vector<vector<int>> grid; // 0 empty, 1 obstacle, 2 death block (shrunk)
    int shrinkStep = 0; // 0..4
    int shrinkTurnCounter = 0;
    int minX=0, minY=0, maxX=9, maxY=9;

    MapModel(){ 
        grid.assign(N, vector<int>(N,0)); 
    }

    bool inBounds(int gx,int gy) const { 
        return gx>=minX && gx<=maxX && gy>=minY && gy<=maxY; 
    }

    bool passable(int gx,int gy) const { 
        if(!inBounds(gx,gy)) return false;
        int v = grid[gy][gx];
        return v == 0 || v == 3;
    }

    void placeObstaclesRandom(int count, const vector<sf::Vector2i>& reserved){
        int tries=0; int placed=0;
        while(placed<count && tries<10000){
            tries++;
            int x=irand(0,N-1), y=irand(0,N-1);
            if(grid[y][x]!=0) continue;
            bool res=false;
            for(auto&r:reserved) {
                if(r.x==x && r.y==y) {
                    res=true;
                    break;
                }
            }
            if(res) continue;
            grid[y][x]=1; 
            placed++;
        }
    }

    void shrinkOnce(){
        if(shrinkStep>=4) return;
        shrinkStep++;
        minX++; minY++; maxX--; maxY--;
        
        for(int x=0;x<N;x++){ 
            if(x<minX||x>maxX){ 
                for(int y=0;y<N;y++) grid[y][x]=2; 
            } 
        }
        for(int y=0;y<N;y++){ 
            if(y<minY||y>maxY){ 
                for(int x=0;x<N;x++) grid[y][x]=2; 
            } 
        }
    }
};

struct AttackEvent { 
    int fromId; 
    int toId; 
    int damage; 
    sf::Vector2i dir; 
};

struct GameModel {
    MapModel map;
    vector<unique_ptr<CharacterModel>> chars; // RAII with unique_ptr
    int activeIndex = 0; // chỉ số trong vector chars: ai đang tới lượt hành động
    int turnNumber = 1; // số lượt hiện tại
    deque<AttackEvent> lastTurnEvents; // các sự kiện tấn công trong lượt trước, lưu lại 5s để hiển thị

    bool wolfRespawnUsed = false; // cờ đánh dấu: sói đã dùng kỹ năng hồi sinh hay chưa

    CharacterModel* byId(int id){ 
        for(auto&c:chars) 
            if(c->id==id) 
                return c.get(); 
        return nullptr; 
    }

    const CharacterModel* byId(int id) const {
        for(auto& c: chars) 
            if(c->id==id) 
                return c.get();
        return nullptr;
    }

    vector<CharacterModel*> aliveChars(){ 
        vector<CharacterModel*> v; 
        for(auto&c:chars) 
            if(c->alive) 
                v.push_back(c.get()); 
        return v; 
    }

    int aliveCount(){ 
        int n=0; 
        for(auto&c:chars) 
            if(c->alive) n++; 
        return n; 
    }
};

struct View {
    sf::RenderWindow& win;
    // Rects public để Controller có thể kiểm tra click lên nút
    sf::FloatRect winnerPlayRect;
    sf::FloatRect winnerExitRect;
    View(sf::RenderWindow& w):win(w){}

    void drawGrid(const MapModel& map){
        auto& C = Config::I();
        sf::RectangleShape cell({(float)C.cell,(float)C.cell});
        cell.setOutlineColor(sf::Color(50,50,50));
        cell.setOutlineThickness(1.f);
        for(int y=0;y<C.mapCells;y++){
            for(int x=0;x<C.mapCells;x++){
                cell.setPosition(C.mapOffset + sf::Vector2f(x*C.cell,y*C.cell));
                if(map.grid[y][x]==0){
                    cell.setFillColor(sf::Color(120,200,120)); 
                } else if(map.grid[y][x]==1){
                    cell.setFillColor(sf::Color(120,80,40));
                } else if(map.grid[y][x]==2){
                    cell.setFillColor(sf::Color(60,30,10));
                } else if(map.grid[y][x]==3){ // HP pickup
                    cell.setFillColor(sf::Color(110,180,110));
                } else {
                    cell.setFillColor(sf::Color(100,100,100));
                }
                win.draw(cell);

                if(map.grid[y][x]==3){
                    float r = C.cell * 0.18f;
                    sf::CircleShape ico(r);
                    ico.setFillColor(sf::Color(50,220,150));
                    ico.setOutlineColor(sf::Color::White);
                    ico.setOutlineThickness(2.f);
                    ico.setOrigin(sf::Vector2f(r, r));
                    ico.setPosition(C.mapOffset + sf::Vector2f(x*C.cell + C.cell*0.5f, y*C.cell + C.cell*0.5f));
                    win.draw(ico);
                    // small plus sign
                    sf::RectangleShape plusV({r*0.25f, r*1.0f});
                    plusV.setFillColor(sf::Color::White);
                    plusV.setOrigin(plusV.getSize()/2.f);
                    plusV.setPosition(ico.getPosition());
                    win.draw(plusV);
                    sf::RectangleShape plusH({r*1.0f, r*0.25f});
                    plusH.setFillColor(sf::Color::White);
                    plusH.setOrigin(plusH.getSize()/2.f);
                    plusH.setPosition(ico.getPosition());
                    win.draw(plusH);
                }
            }
        }
        // viền vùng còn sống
        sf::RectangleShape border;
        border.setPosition(C.mapOffset + sf::Vector2f(map.minX*C.cell, map.minY*C.cell));
        border.setSize(sf::Vector2f((map.maxX-map.minX+1)*C.cell, (map.maxY-map.minY+1)*C.cell));
        border.setFillColor(sf::Color::Transparent);
        border.setOutlineColor(sf::Color::Black);
        border.setOutlineThickness(3.f);
        win.draw(border);
    }

    sf::Color colorFor(ClassType t){
        switch(t){
            case ClassType::BlackWolf: return sf::Color(30,30,30);
            case ClassType::GreyWolf: return sf::Color(140,140,140);
            case ClassType::Bear: return sf::Color(120,70,20);
            case ClassType::Tiger: return sf::Color(250,140,20);
        }
        return sf::Color::White;
    }

    void drawChar(const CharacterModel& c){
        auto& C = Config::I();
        sf::Vector2f pos = C.mapOffset + sf::Vector2f(c.x*C.cell, c.y*C.cell);
        sf::RectangleShape body({(float)C.cell,(float)C.cell});
        body.setPosition(pos);
        body.setFillColor(colorFor(c.type));
        body.setOutlineColor(sf::Color::White);
        body.setOutlineThickness(2.f);
        win.draw(body);
        // thanh hp
        float hpPerc = max(0,c.hp) / 8.f; // max hp = 8
        sf::RectangleShape hp({C.cell*hpPerc, 10}); 
        hp.setPosition(pos + sf::Vector2f(0, C.cell-12)); 
        hp.setFillColor(sf::Color::Red); 
        win.draw(hp);
    }

    void drawSidePanel(const GameModel& gm, int secondsLeft, int planningActiveId, float timerPerc, bool showWarning){ 
        auto& C = Config::I();
        sf::RectangleShape pane({(float)C.sideW,(float)C.winH}); 
        pane.setPosition(C.sideOffset); 
        pane.setFillColor(sf::Color(30,30,40)); 
        win.draw(pane);

        // --- Font ---
        static sf::Font font;
        static bool fontLoaded = false;
        if (!fontLoaded) {
            if (!font.openFromFile("ARIAL.TTF")) {
                throw std::runtime_error("Không thể mở font arial.ttf");
            }
            fontLoaded = true;
        }

        // --- Thanh thời gian ---
        sf::RectangleShape barBg({C.sideW-80.f, 30.f}); 
        barBg.setPosition(C.sideOffset + sf::Vector2f(40,60)); 
        barBg.setFillColor(sf::Color(80,80,90)); 
        win.draw(barBg);

        sf::RectangleShape bar({(C.sideW-80.f)*timerPerc, 30.f}); 
        bar.setPosition(C.sideOffset + sf::Vector2f(40,60)); 
        bar.setFillColor(sf::Color(160,200,255)); 
        win.draw(bar);

        SevenSegment::drawNumber(win, secondsLeft, 
            sf::FloatRect(
                sf::Vector2f(C.sideOffset.x+130, 120.f), 
                sf::Vector2f(C.sideW-260, 150.f)
            ), 
            sf::Color(220,230,255));

        // --- Thông tin nhân vật đang active ---
        if(planningActiveId != -1){
            const CharacterModel* cur = nullptr; 
            for(auto& c: gm.chars) 
                if(c->id == planningActiveId) {
                    cur = c.get();
                    break;
                }
            if(cur && cur->alive){  
                sf::RectangleShape card({C.sideW-80.f, 120.f}); 
                card.setPosition(C.sideOffset + sf::Vector2f(40,320)); 
                card.setFillColor(sf::Color(50,50,70)); 
                card.setOutlineColor(sf::Color::White); 
                card.setOutlineThickness(2.f); 
                win.draw(card);

                // color block icon
                sf::RectangleShape icon({80,80}); 
                icon.setPosition(card.getPosition()+sf::Vector2f(20,20)); 
                icon.setFillColor(colorFor(cur->type)); 
                icon.setOutlineColor(sf::Color::White); 
                icon.setOutlineThickness(2.f); 
                win.draw(icon);

                // Stats text
                sf::Text hpTxt(font, "HP: " + std::to_string(cur->hp), 26);
                hpTxt.setFillColor(sf::Color::Red);
                hpTxt.setPosition(sf::Vector2f(card.getPosition().x + 120, card.getPosition().y + 10));
                win.draw(hpTxt);

                sf::Text dmgTxt(font, "DAMAGE: " + std::to_string(cur->dmg), 26);
                dmgTxt.setFillColor(sf::Color(200,200,200));
                dmgTxt.setPosition(sf::Vector2f(card.getPosition().x + 120, card.getPosition().y + 45));
                win.draw(dmgTxt);

                // Hiển thị tốc độ thực tế của nhân vật: với Bear tính theo movesSinceReset (mỗi 3 lượt di 2 ô)
                // int displaySpeed = cur->speed;
                // if(cur->type == ClassType::Bear){
                //     displaySpeed = ((cur->movesSinceReset + 1) % 3 == 0) ? 2 : 1;
                // }
                sf::Text spdTxt(font, "SPEED: " + std::to_string(cur->speed), 26);
                spdTxt.setFillColor(sf::Color(200,200,200));
                spdTxt.setPosition(sf::Vector2f(card.getPosition().x + 120, card.getPosition().y + 80));
                win.draw(spdTxt);
            }
        }

        // --- Lượt còn lại để thu nhỏ ---
        int turnsToShrink = 3 - (gm.map.shrinkTurnCounter % 3);
        if (gm.map.shrinkStep < 4) {
            sf::Text shrinkTxt(font, "Shrink in: " + to_string(turnsToShrink) + " turn(s)", 28);
            shrinkTxt.setFillColor(sf::Color(255,200,100));
            shrinkTxt.setPosition(sf::Vector2f(C.sideOffset.x + 85, C.winH - 120.f));
            win.draw(shrinkTxt);
        } else {
            sf::Text doneTxt(font, "Map fully shrunk", 28);
            doneTxt.setFillColor(sf::Color(200,100,100));
            doneTxt.setPosition(sf::Vector2f(C.sideOffset.x + 85, C.winH - 120.f));
            win.draw(doneTxt);
        }

        // --- Cảnh báo ---
        if(showWarning){
            sf::RectangleShape warn({350,80}); 
            warn.setPosition(C.sideOffset+sf::Vector2f(25, C.winH - 230.f)); 
            warn.setFillColor(sf::Color(120,40,40)); 
            warn.setOutlineColor(sf::Color::Yellow); 
            warn.setOutlineThickness(4.f); 
            win.draw(warn);

            sf::Text warnTxt(font, "WARNING: Shrinking soon!", 24);
            warnTxt.setFillColor(sf::Color::White);
            warnTxt.setPosition(sf::Vector2f(warn.getPosition().x + 30, warn.getPosition().y + 25));
            win.draw(warnTxt);
        }
    }

    void drawAttacks(const GameModel& gm){
        auto& C = Config::I();

        static sf::Font font;
        static bool fontLoaded = false;
        if (!fontLoaded) {
            if (!font.openFromFile("ARIAL.TTF")) {
                throw std::runtime_error("Không thể mở font arial.ttf");
            }
            fontLoaded = true;
        }

        for(const auto& e: gm.lastTurnEvents){
            const CharacterModel* a = gm.byId(e.fromId);
            const CharacterModel* b = gm.byId(e.toId);
            if(!a || !b) continue;

            // --- Attacker arrow ---
            sf::Vector2f apos = C.mapOffset + sf::Vector2f(a->x*C.cell, a->y*C.cell);

            sf::ConvexShape arrow;
            arrow.setPointCount(7); // mũi tên gồm thân + đầu
            float w = (float)C.cell * 0.6f;
            float h = 14.f;

            // thân ngang
            arrow.setPoint(0, {0, -h/2});
            arrow.setPoint(1, {w*0.7f, -h/2});
            arrow.setPoint(2, {w*0.7f, -h});
            arrow.setPoint(3, {w, 0});   // đầu nhọn
            arrow.setPoint(4, {w*0.7f, h});
            arrow.setPoint(5, {w*0.7f, h/2});
            arrow.setPoint(6, {0, h/2});

            arrow.setFillColor(sf::Color::Yellow);

            arrow.setPosition(sf::Vector2f(apos.x + C.cell/2, apos.y + C.cell/2));

            float rot = 0.f;
            if(e.dir.x==1) rot = 0.f;
            else if(e.dir.x==-1) rot = 180.f;
            else if(e.dir.y==1) rot = 90.f;
            else if(e.dir.y==-1) rot = 270.f;

            arrow.setRotation(sf::degrees(rot));
            win.draw(arrow);

            // --- Target broken heart ---
            sf::Vector2f bpos = C.mapOffset + sf::Vector2f(b->x*C.cell, b->y*C.cell);

            sf::ConvexShape heart;
            heart.setPointCount(8);

            float cx = bpos.x + C.cell/2;
            float cy = bpos.y + C.cell/2;
            float r = C.cell/2.5f;

            // vẽ kiểu trái tim bị nứt làm 2 nửa
            heart.setPoint(0, {cx, cy - r*0.6f});
            heart.setPoint(1, {cx - r*0.8f, cy - r*0.6f});
            heart.setPoint(2, {cx - r, cy});
            heart.setPoint(3, {cx, cy + r});
            heart.setPoint(4, {cx, cy - r*0.6f});
            heart.setPoint(5, {cx + r*0.8f, cy - r*0.6f});
            heart.setPoint(6, {cx + r, cy});
            heart.setPoint(7, {cx, cy + r});

            heart.setFillColor(sf::Color(220,50,50));
            heart.setOutlineColor(sf::Color::Black);
            heart.setOutlineThickness(2.f);
            win.draw(heart);

            // --- Damage text ---
            sf::Text dmgTxt(font, "-" + std::to_string(e.damage), 28);
            dmgTxt.setFillColor(sf::Color::White);

            sf::FloatRect bounds = dmgTxt.getLocalBounds();
            dmgTxt.setOrigin(sf::Vector2f(bounds.size.x/2, bounds.size.y/2));
            dmgTxt.setPosition(sf::Vector2f(cx, cy - 5.f));

            win.draw(dmgTxt);
        }
    }


    void drawMenu() {
        auto& C = Config::I();

        // Nền
        sf::RectangleShape bg({(float)C.winW, (float)C.winH});
        bg.setFillColor(sf::Color(30, 30, 50));
        win.draw(bg);

        static sf::Font font;
        static bool loaded = false;
        if (!loaded) {
            if (!font.openFromFile("ARIAL.TTF")) {
                throw runtime_error("Không tìm thấy font arial.ttf");
            }
            loaded = true;
        }

        auto drawBtn = [&](sf::Vector2f pos, const string& textStr, bool hover) {
            sf::RectangleShape rect(C.btnSize);
            rect.setPosition(pos);
            rect.setFillColor(hover ? sf::Color(180, 180, 220) : sf::Color(100, 100, 160));
            rect.setOutlineColor(sf::Color::White);
            rect.setOutlineThickness(3.f);
            win.draw(rect);

            sf::Text text(font, textStr, 40);
            text.setFillColor(sf::Color::White);

            // canh giữa chữ trong nút
            sf::FloatRect tBounds = text.getLocalBounds();
            text.setOrigin(sf::Vector2f(tBounds.size.x / 2, tBounds.size.y / 2));
            text.setPosition(sf::Vector2f(pos.x + C.btnSize.x / 2, pos.y + C.btnSize.y / 2 - 5));

            if (hover) {
                text.setScale(sf::Vector2f(1.1f, 1.1f)); // zoom nhẹ khi hover
            }

            win.draw(text);
        };

        // Lấy vị trí chuột
        sf::Vector2i mousePos = sf::Mouse::getPosition(win);
        sf::FloatRect startRect(C.btnStartPos, C.btnSize);
        sf::FloatRect exitRect(C.btnExitPos, C.btnSize);

        bool hoverStart = startRect.contains(sf::Vector2((float)mousePos.x, (float)mousePos.y));
        bool hoverExit = exitRect.contains(sf::Vector2((float)mousePos.x, (float)mousePos.y));

        drawBtn(C.btnStartPos, "Start Game", hoverStart);
        drawBtn(C.btnExitPos, "Exit", hoverExit);

        // Tiêu đề game với animation
        static float time = 0.f;
        time += 0.05f; 
        sf::Text title(font, "CLASH OF APEX", 70);
        title.setFillColor(sf::Color(255, 200, 50));

        float scale = 1.0f + 0.05f * std::sin(time);
        title.setScale(sf::Vector2f(scale, scale));

        sf::FloatRect tb = title.getLocalBounds();
        title.setOrigin(sf::Vector2f(tb.size.x / 2, tb.size.y / 2));
        title.setPosition(sf::Vector2f(C.winW / 2, 100.f));

        win.draw(title);
    }

    void drawWinnerOverlay(const string& winner){
        auto& C = Config::I();
        static sf::Font font;
        static bool loaded=false;
        if(!loaded){
            if(!font.openFromFile("ARIAL.TTF")) {
                throw std::runtime_error("Không thể mở font arial.ttf");
            }
            loaded = true;
        }

        // panel hơi cao hơn để chứa thông báo lớn
        sf::Vector2f size((float)C.winW * 0.8f, (float)C.winH * 0.36f);
        sf::RectangleShape panel(size);
        panel.setFillColor(sf::Color(20,20,30,220));
        panel.setOutlineColor(sf::Color::White);
        panel.setOutlineThickness(3.f);
        sf::Vector2f panelPos((C.winW - size.x)/2.f, (C.winH - size.y)/2.f);
        panel.setPosition(panelPos);
        win.draw(panel);

        // Thông báo to hơn
        sf::Text t(font, winner, 84);
        t.setFillColor(sf::Color::White);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(sf::Vector2f(b.size.x/2.f, b.size.y/2.f));
        // đặt chữ hơi trên trung tâm panel để có không gian cho nút bên dưới
        t.setPosition(sf::Vector2f(C.winW/2.f, panelPos.y + 40.f + b.size.y/2.f));
        win.draw(t);

        // Nút Play Again và Exit đặt phía dưới chữ, đẩy xuống nhiều hơn để không che chữ
        sf::Vector2f btnSize{220.f, 70.f};
        float gap = 40.f;

        // tính vị trí y dựa trên đáy chữ và đẩy xuống (tăng khoảng cách từ 32 -> 80)
        float textBottom = t.getPosition().y + b.size.y/2.f;
        float desiredButtonsY = textBottom + 80.f;

        // đảm bảo nút không bay ra ngoài panel
        float maxButtonsY = panelPos.y + size.y - btnSize.y - 20.f;
        float buttonsY = min(desiredButtonsY, maxButtonsY);

        // đặt 2 nút nằm cạnh nhau, canh giữa panel
        float totalWidth = btnSize.x * 2 + gap;
        float leftX = panelPos.x + (size.x - totalWidth) / 2.f;
        sf::Vector2f playPos = sf::Vector2f(leftX, buttonsY);
        sf::Vector2f exitPos = sf::Vector2f(leftX + btnSize.x + gap, buttonsY);

        winnerPlayRect = sf::FloatRect(playPos, btnSize);
        winnerExitRect = sf::FloatRect(exitPos, btnSize);

        sf::Vector2i mpos = sf::Mouse::getPosition(win);
        bool hoverPlay = winnerPlayRect.contains(sf::Vector2f((float)mpos.x,(float)mpos.y));
        bool hoverExit = winnerExitRect.contains(sf::Vector2f((float)mpos.x,(float)mpos.y));

        sf::RectangleShape playBtn(btnSize); playBtn.setPosition(playPos);
        playBtn.setFillColor(hoverPlay ? sf::Color(80,160,120) : sf::Color(60,140,100));
        playBtn.setOutlineColor(sf::Color::White); playBtn.setOutlineThickness(2.f);
        win.draw(playBtn);

        sf::Text playTxt(font, "Play Again", 30);
        playTxt.setFillColor(sf::Color::White);
        sf::FloatRect pb = playTxt.getLocalBounds();
        playTxt.setOrigin(sf::Vector2f(pb.size.x/2.f, pb.size.y/2.f));
        playTxt.setPosition(sf::Vector2f(playPos.x + btnSize.x/2.f, playPos.y + btnSize.y/2.f - 6.f));
        win.draw(playTxt);

        sf::RectangleShape exitBtn(btnSize); exitBtn.setPosition(exitPos);
        exitBtn.setFillColor(hoverExit ? sf::Color(160,80,80) : sf::Color(140,60,60));
        exitBtn.setOutlineColor(sf::Color::White); exitBtn.setOutlineThickness(2.f);
        win.draw(exitBtn);

        sf::Text exitTxt(font, "Exit to Menu", 30);
        exitTxt.setFillColor(sf::Color::White);
        sf::FloatRect eb = exitTxt.getLocalBounds();
        exitTxt.setOrigin(sf::Vector2f(eb.size.x/2.f, eb.size.y/2.f));
        exitTxt.setPosition(sf::Vector2f(exitPos.x + btnSize.x/2.f, exitPos.y + btnSize.y/2.f - 6.f));
        win.draw(exitTxt);
    }
};

enum class Scene { Menu, Game, Resolve };

struct Controller {
    GameModel gm;
    View view;
    Scene scene = Scene::Menu;

    // Xử lý input hướng: di chuyển nếu ô trống, phá chướng ngại nếu là obstacle,
    // tấn công nếu có kẻ địch, nếu đồng minh thì không làm gì.
    void processDirectionalInput(CharacterModel* cur, int dx, int dy){
        if(!cur) return;
        int tx = cur->x + dx, ty = cur->y + dy;
        // out of bounds or death tile -> no action
        if(!gm.map.inBounds(tx,ty) || gm.map.grid[ty][tx]==2){
            AudioHub::I().sTick().play();
            return;
        }

        // tìm occupant
        CharacterModel* occ = nullptr;
        for(auto& oc : gm.chars){
            if(oc->alive && oc->x==tx && oc->y==ty){
                occ = oc.get();
                break;
            }
        }

        auto isWolf = [](ClassType t){ return t==ClassType::BlackWolf || t==ClassType::GreyWolf; };

        if(occ){
            // cùng phe -> không làm gì
            bool sameFaction = (cur->type == occ->type) || (isWolf(cur->type) && isWolf(occ->type));
            if(sameFaction){
                AudioHub::I().sTick().play();
                return;
            }
            // kẻ địch -> lên kế hoạch tấn công hướng này
            cur->planned.type = Action::Attack;
            cur->plannedDir = {dx,dy};
            cur->hasActed = true;
            AudioHub::I().sAttack().play();
            tryConsumePickup(*cur);
            return;
        }

        if(gm.map.grid[ty][tx]==1){
            // Lên kế hoạch phá chướng ngại ở bước Resolve (tiêu tốn lượt như tấn công)
            cur->planned.type = Action::Attack;
            cur->plannedDir = {dx,dy};
            cur->hasActed = true;
            AudioHub::I().sTick().play(); // feedback ngay khi chọn
            tryConsumePickup(*cur);
            return;
        }

        // ô trống và passable -> di chuyển
        if(gm.map.passable(tx,ty)){
            if(dx==0 && dy==-1) cur->planned.type = Action::MoveUp;
            else if(dx==0 && dy==1) cur->planned.type = Action::MoveDown;
            else if(dx==-1 && dy==0) cur->planned.type = Action::MoveLeft;
            else if(dx==1 && dy==0) cur->planned.type = Action::MoveRight;
            cur->plannedDir = {dx,dy};
            cur->hasActed = true;
            AudioHub::I().sTick().play();
            tryConsumePickup(*cur);
            return;
        }

        AudioHub::I().sTick().play();
    }

    float phaseTime = 0.f;
    float phaseLimit = 0.f;
    int secondsLeftShown = 0;

    Controller(sf::RenderWindow& w):view(w){ }

    sf::Vector2i randFreeCell(){
        while(true){ 
            int x=irand(gm.map.minX,gm.map.maxX), y=irand(gm.map.minY,gm.map.maxY); 
            if(gm.map.grid[y][x]==0){ 
                bool occ=false; 
                for(auto&c:gm.chars) 
                    if(c->alive && c->x==x && c->y==y) {
                        occ=true;
                        break;
                    } 
                if(!occ) return {x,y}; 
            } 
        }
    }

    // spawn one 1-HP pickup on a random free cell (called after each shrink)
    void spawnHpPickup(){
        auto p = randFreeCell();
        gm.map.grid[p.y][p.x] = 3;
    }

    // If character stands on an HP pickup, consume it (gain +1 HP) and remove pickup
    void tryConsumePickup(CharacterModel& c){
        if(!gm.map.inBounds(c.x,c.y)) return;
        if(gm.map.grid[c.y][c.x] == 3){
            gm.map.grid[c.y][c.x] = 0;
            c.hp += 1;
            AudioHub::I().sTick().play();
        }
    }

    void initGame(){
        gm = GameModel{}; // reset
        
        vector<sf::Vector2i> fixed = {
            {1,1},{8,1},{1,8},{8,8},{5,5},{0,9},{9,0},{4,1}
        };
        shuffle(fixed.begin(), fixed.end(), rng());
        // tạo 4 nhân vật với lớp ngẫu nhiên, vị trí cố định
        array<ClassType,4> classes = {ClassType::BlackWolf, ClassType::GreyWolf, ClassType::Bear, ClassType::Tiger};
        shuffle(classes.begin(), classes.end(), rng());
        for(int i=0;i<4;i++){
            auto pos = fixed[i];
            gm.chars.emplace_back(make_unique<CharacterModel>(classes[i], i, pos.x, pos.y));
        }

        gm.wolfRespawnUsed = false;

        // đặt chướng ngại vật ngẫu nhiên, trừ các vị trí cố định
        vector<sf::Vector2i> reserved; 
        for(int i=0;i<4;i++) 
            reserved.push_back(fixed[i]);
        gm.map.placeObstaclesRandom(10, reserved);

        // chuyển sang trạng thái chơi
        scene = Scene::Game;
        gm.activeIndex = 0;
        phaseTime = 0.f; 
        phaseLimit = 10.f; 
        secondsLeftShown = (int)phaseLimit;
    }

    bool tryMove(CharacterModel& c, int dx, int dy){
        int tx=c.x + dx , ty=c.y + dy;
        if(!gm.map.passable(tx,ty)) return false;

        for(auto&oc:gm.chars) 
            if(oc->alive && oc->id!=c.id && oc->x==tx && oc->y==ty) {
                return false;
            }

        return true;
    }

    void move(CharacterModel& c, int dx, int dy){
        int steps = c.speed;
        int nx=c.x, ny=c.y;
        for(int s=0;s<steps;s++){
            int tx = nx + dx, ty = ny + dy;
            if(!gm.map.passable(tx,ty)) break;
            
            bool occ=false; 
            for(auto&oc:gm.chars) 
                if(oc->alive && oc->id!=c.id && oc->x==tx && oc->y==ty) {
                    occ=true;
                    break;
                }
            if(occ) break;
            // bước đi thành công -> cập nhật vị trí trung gian
            nx=tx; ny=ty;

            // nếu có HP pickup trên ô trung gian thì ăn ngay lập tức
            if(gm.map.inBounds(ny, nx) && gm.map.grid[ny][nx] == 3){
                gm.map.grid[ny][nx] = 0;
                c.hp += 1;
                AudioHub::I().sTick().play();
            }
        }
        if(nx!=c.x || ny!=c.y){ 
            c.x=nx; 
            c.y=ny;
            // cuối cùng vẫn an toàn gọi thêm (nếu có) - nhưng thường đã ăn trên đường
            tryConsumePickup(c);
        }
    }

    void planInput(CharacterModel& c, const sf::Event& e){
        const auto* keyPressed = e.getIf<sf::Event::KeyPressed>();
        if(!keyPressed) return;
        switch(keyPressed->code){
            case sf::Keyboard::Key::W: 
            case sf::Keyboard::Key::Up:
                c.planned.type=Action::MoveUp; 
                break;
            case sf::Keyboard::Key::S: 
            case sf::Keyboard::Key::Down:
                c.planned.type=Action::MoveDown;
                break;
            case sf::Keyboard::Key::A: 
            case sf::Keyboard::Key::Left:
                c.planned.type=Action::MoveLeft;
                break;
            case sf::Keyboard::Key::D: 
            case sf::Keyboard::Key::Right: 
                c.planned.type=Action::MoveRight; 
                break;
            case sf::Keyboard::Key::Q:
                c.planned.type=Action::Skill;
                break;
            default: 
                break;
        }

    }

    sf::Vector2i dirFromAction(Action::Type t){
        if(t==Action::MoveUp) return {0,-1};
        if(t==Action::MoveDown) return {0,1};
        if(t==Action::MoveLeft) return {-1,0};
        if(t==Action::MoveRight) return {1,0};
        return {0,0};
    }

    int resolveAttack(CharacterModel& attacker, const sf::Vector2i& dir, bool isSkill){
        int tx = attacker.x + dir.x; 
        int ty = attacker.y + dir.y;
        int dmg = isSkill ? 6 : attacker.dmg;

        auto isWolfType = [](ClassType t){
            return t == ClassType::BlackWolf || t == ClassType::GreyWolf;
        };

        // Nếu là ô chướng ngại vật -> phá ở bước Resolve (tiêu tốn lượt)
        if(gm.map.inBounds(tx,ty) && gm.map.grid[ty][tx]==1){
            gm.map.grid[ty][tx] = 0;
            // Ghi sự kiện để hiển thị hiệu ứng (toId = -1 => obstacle)
            gm.lastTurnEvents.push_back({attacker.id, -1, 0, dir});
            return -1;
        }

        for(auto& t: gm.chars){
            if(t->alive && t->x==tx && t->y==ty){
                // Nếu cả attacker và target đều là sói (cùng phe) thì không tấn công
                if(isWolfType(attacker.type) && isWolfType(t->type)){
                    return -1;
                }

                t->hp -= dmg; 
                if(t->hp<=0){ 
                    t->alive=false; 
                }
                gm.lastTurnEvents.push_back({attacker.id, t->id, dmg, dir});
                return t->id;
            }
        }
        return -1;
    }

    void performResolution(){
        gm.lastTurnEvents.clear();
        
        for(auto& cptr: gm.chars){ 
            auto& c=*cptr; 
            if(!c.alive) 
                continue; 
            if(c.planned.type==Action::MoveUp || c.planned.type==Action::MoveDown || 
               c.planned.type==Action::MoveLeft || c.planned.type==Action::MoveRight){
                move(c, c.plannedDir.x, c.plannedDir.y);
            }
        }

        // Tấn công
        for(auto& cptr: gm.chars){
            auto& c=*cptr; 
            if(!c.alive) 
                continue;

            if(c.planned.type==Action::Attack){
                resolveAttack(c, c.plannedDir, false);
            } else if(c.planned.type==Action::Skill && c.type==ClassType::Tiger && c.tigerSkillLeft>0){
                resolveAttack(c, c.plannedDir, true);
                c.tigerSkillLeft--;
                c.speed = (irand(0,1)==0?2:4);
            }
        }

        for(auto& cptr: gm.chars){
            if(cptr->alive) tryConsumePickup(*cptr);
        }

        // Wolf skill check helper (được gọi cả trước và sau khi shrink để đảm bảo hồi sinh ngay cả khi chết do shrink)
        auto tryWolfRespawn = [&](){
            if(gm.wolfRespawnUsed) return;
            int aliveBlack=0, aliveGrey=0, deadBlack=0, deadGrey=0;
            for(auto& cptr: gm.chars){ 
                if(cptr->type==ClassType::BlackWolf) {
                    if(cptr->alive) aliveBlack++; 
                    else deadBlack++;
                }
                if(cptr->type==ClassType::GreyWolf) {
                    if(cptr->alive) aliveGrey++; 
                    else deadGrey++;
                }
            }
            if((aliveBlack==1 && deadGrey==1) || (aliveGrey==1 && deadBlack==1)){
                ClassType respawnType = (deadBlack==1 ? ClassType::BlackWolf : ClassType::GreyWolf);
                auto p = randFreeCell();
                int nid = (int)gm.chars.size();
                gm.chars.emplace_back(make_unique<CharacterModel>(respawnType, nid, p.x, p.y));
                gm.wolfRespawnUsed = true;
            }
        };

        // Kiểm tra hồi sinh trước khi shrink (trường hợp bị giết bởi tấn công)
        tryWolfRespawn();

        // Reset kế hoạch
        for(auto& cptr: gm.chars) 
            cptr->planned.type = Action::None;

        // Xử lý thu nhỏ bản đồ
        gm.map.shrinkTurnCounter++;
        if(gm.map.shrinkTurnCounter%3==0 && gm.map.shrinkStep<4){
            gm.map.shrinkOnce();

            spawnHpPickup();

            auto s = AudioHub::I().sShrink(); 
            s.play();
            shrinkWarningTimer = 5.f;

            for(auto& cptr: gm.chars){ 
                auto& c=*cptr; 
                if(!c.alive) continue; 
                if(!gm.map.inBounds(c.x,c.y) || gm.map.grid[c.y][c.x]==2){ 
                    c.alive=false; 
                } 
            }
            // Kiểm tra hồi sinh sau khi shrink (trường hợp bị giết bởi thu nhỏ)
            tryWolfRespawn();
        }
    }

    float shrinkWarningTimer = 0.f;

    int nextAliveIndex(int start){
        int n = (int)gm.chars.size();
        for(int i=0;i<n;i++){
            int idx = (start + i) % n;
            if(gm.chars[idx]->alive) return idx;
        }
        return -1;
    }

    void update(float dt){
        // Nếu đã có người thắng thì dừng tiến trình trận (giữ overlay) — không tiến thời gian/logic nữa
        if(scene != Scene::Menu && !computeWinner().empty()){
            return;
        }
        phaseTime += dt;

        if(scene==Scene::Menu){
            return;
        }

        if(scene==Scene::Game){
            secondsLeftShown = (int)ceil(max(0.f, phaseLimit - phaseTime));

            // Fixed: Tìm nhân vật đang hoạt động (bỏ qua nhân vật đã chết)
            CharacterModel* cur = nullptr;
            if(gm.activeIndex < (int)gm.chars.size() && gm.chars[gm.activeIndex]->alive) {
                cur = gm.chars[gm.activeIndex].get();
            }

            // Nếu nhân vật hiện tại đã chết hoặc đã hành động -> chuyển lượt
            if(!cur || cur->hasActed){
                do {
                    gm.activeIndex++;
                    if(gm.activeIndex >= (int)gm.chars.size()){
                        gm.activeIndex = 0;
                        scene = Scene::Resolve;
                        phaseTime = 0.f; 
                        phaseLimit = 10.f;
                        auto s = AudioHub::I().sTick(); 
                        s.play();
                        performResolution();
                        return;
                    }
                } while(gm.activeIndex < (int)gm.chars.size() && !gm.chars[gm.activeIndex]->alive);
                
                phaseTime = 0.f; 
                phaseLimit = 10.f; 
                secondsLeftShown=(int)phaseLimit;
                if(gm.activeIndex < (int)gm.chars.size()){
                    gm.chars[gm.activeIndex]->hasActed = false;
                }
                return;
            }

            if(phaseTime>=phaseLimit){
                do {
                    gm.activeIndex++;
                    if(gm.activeIndex >= (int)gm.chars.size()){
                        gm.activeIndex = 0;
                        scene = Scene::Resolve;
                        phaseTime = 0.f; 
                        phaseLimit = 10.f;
                        
                        auto s = AudioHub::I().sTick(); 
                        s.play();
                        
                        performResolution();
                        return;
                    }
                } while(gm.activeIndex < (int)gm.chars.size() && !gm.chars[gm.activeIndex]->alive);
                
                phaseTime = 0.f; 
                phaseLimit = 10.f; 
                secondsLeftShown=(int)phaseLimit;
                if(gm.activeIndex < (int)gm.chars.size()){
                    gm.chars[gm.activeIndex]->hasActed = false;
                }
            }
        } else if(scene==Scene::Resolve){
            secondsLeftShown = (int)ceil(max(0.f, phaseLimit - phaseTime));
            if(phaseTime>=phaseLimit){
                gm.turnNumber++;
                for(auto& cptr : gm.chars){
                   if(cptr->type == ClassType::Bear){
                       cptr->speed = (gm.turnNumber >= 4) ? 2 : 1;
                   }
               }
                scene = Scene::Game;
                phaseTime = 0.f; 
                phaseLimit = 10.f; 
                secondsLeftShown=(int)phaseLimit;

                // Tìm nhân vật sống đầu tiên để bắt đầu lượt mới
                gm.activeIndex = 0;
                while(gm.activeIndex < (int)gm.chars.size() && !gm.chars[gm.activeIndex]->alive) {
                    gm.activeIndex++;
                }
                if(gm.activeIndex < (int)gm.chars.size()){
                    gm.chars[gm.activeIndex]->hasActed = false;
                }
            }
        }

        if(shrinkWarningTimer>0.f){ 
            shrinkWarningTimer -= dt; 
        }
    }

    void handleEvent(const sf::Event& e){
        auto& C = Config::I();
        if(scene==Scene::Menu){
            if(const auto* mouseButton = e.getIf<sf::Event::MouseButtonPressed>()){
                sf::Vector2f m((float)mouseButton->position.x, (float)mouseButton->position.y);
                sf::FloatRect start(C.btnStartPos, C.btnSize);
                sf::FloatRect exit (C.btnExitPos,  C.btnSize);
                if(start.contains(m)){ 
                    initGame(); 
                    return; 
                }
                if(exit.contains(m)){ 
                    view.win.close(); 
                    return; 
                }
            }
            if(const auto* keyPressed = e.getIf<sf::Event::KeyPressed>()){
                if(keyPressed->code == sf::Keyboard::Key::Enter){ 
                    initGame(); 
                    return; 
                }
            }
            return;
        }

        // Nếu đã có người thắng, xử lý click lên overlay: Play Again / Exit
        if(!computeWinner().empty()){
            if(const auto* mouseButton = e.getIf<sf::Event::MouseButtonPressed>()){
                sf::Vector2f m((float)mouseButton->position.x, (float)mouseButton->position.y);
                if(view.winnerPlayRect.contains(m)){
                    initGame();
                    return;
                }
                if(view.winnerExitRect.contains(m)){
                    scene = Scene::Menu;
                    return;
                }
            }
            // khi overlay hiện, chặn các input khác
            return;
        }

        if(scene==Scene::Game){
            if(const auto* keyPressed = e.getIf<sf::Event::KeyPressed>()){
                if(keyPressed->code==sf::Keyboard::Key::Escape){ 
                    scene=Scene::Menu;
                    return; 
                }
            }
            
            // Fixed: Chỉ xử lý input cho nhân vật còn sống
            CharacterModel* cur = nullptr;
            if(gm.activeIndex < (int)gm.chars.size() && gm.chars[gm.activeIndex]->alive) {
                cur = gm.chars[gm.activeIndex].get();
            }
            
            if(cur && cur->alive){
                if(const auto* keyPressed = e.getIf<sf::Event::KeyPressed>()){
                    if (cur->hasActed) return;

                    // switch (keyPressed->code) {
                    //     case sf::Keyboard::Key::W:
                    //     case sf::Keyboard::Key::Up: {
                    //         bool moved = tryMove(*cur, 0, -1);
                    //         if (moved) { 
                    //             cur->planned.type = Action::MoveUp; 
                    //             cur->hasActed = true; 
                    //         } else {
                    //             AudioHub::I().sTick().play();
                    //         }
                    //     } break;

                    //     case sf::Keyboard::Key::S:
                    //     case sf::Keyboard::Key::Down: {
                    //         bool moved = tryMove(*cur, 0, 1);
                    //         if (moved) { 
                    //             cur->planned.type = Action::MoveDown; 
                    //             cur->hasActed = true; 
                    //         } else {
                    //             AudioHub::I().sTick().play();
                    //         }
                    //     } break;

                    //     case sf::Keyboard::Key::A:
                    //     case sf::Keyboard::Key::Left: {
                    //         bool moved = tryMove(*cur, -1, 0);
                    //         if (moved) { 
                    //             cur->planned.type = Action::MoveLeft; 
                    //             cur->hasActed = true; 
                    //         } else {
                    //             AudioHub::I().sTick().play();
                    //         }
                    //     } break;

                    //     case sf::Keyboard::Key::D:
                    //     case sf::Keyboard::Key::Right: {
                    //         bool moved = tryMove(*cur, 1, 0);
                    //         if (moved) { 
                    //             cur->planned.type = Action::MoveRight; 
                    //             cur->hasActed = true; 
                    //         } else {
                    //             AudioHub::I().sTick().play();
                    //         }
                    //     } break;

                        

                    switch (keyPressed->code) {
                        case sf::Keyboard::Key::W:
                        case sf::Keyboard::Key::Up:
                            processDirectionalInput(cur, 0, -1);
                            break;
                        case sf::Keyboard::Key::S:
                        case sf::Keyboard::Key::Down:
                            processDirectionalInput(cur, 0, 1);
                            break;
                        case sf::Keyboard::Key::A:
                        case sf::Keyboard::Key::Left:
                            processDirectionalInput(cur, -1, 0);
                            break;
                        case sf::Keyboard::Key::D:
                        case sf::Keyboard::Key::Right:
                            processDirectionalInput(cur, 1, 0);
                            break;

                        case sf::Keyboard::Key::Q: {
                            if (cur->type == ClassType::Tiger && cur->tigerSkillLeft > 0) {
                                cur->planned.type = Action::Skill;
                                cur->hasActed = true;
                                AudioHub::I().sAttack().play();
                            } else {
                                AudioHub::I().sTick().play();
                            }
                        } break;

                        default: 
                            break;
                    }
                }
            }
        }
    }

    // Trả về chuỗi rỗng nếu chưa có người thắng, hoặc "Tiger wins"/"Bear wins"/"Wolves win"
    string computeWinner(){
        int aliveTiger=0, aliveBear=0, aliveBlack=0, aliveGrey=0;
        for(auto& cptr: gm.chars){
            if(!cptr->alive) continue;
            switch(cptr->type){
                case ClassType::Tiger: ++aliveTiger; break;
                case ClassType::Bear:  ++aliveBear;  break;
                case ClassType::BlackWolf: ++aliveBlack; break;
                case ClassType::GreyWolf:  ++aliveGrey;  break;
            }
        }
        
        int factionsAlive = 0;
        if(aliveTiger > 0) ++factionsAlive;
        if(aliveBear  > 0) ++factionsAlive;
        if(aliveBlack + aliveGrey > 0) ++factionsAlive;

        if(factionsAlive == 1){
            if(aliveTiger > 0) return "Tiger wins";
            if(aliveBear  > 0) return "Bear wins";
            return "Wolves win";
        }
        return "";
    }

    void render(){
        view.win.clear(sf::Color(12,12,20));
        if(scene==Scene::Menu){
            view.drawMenu();
            view.win.display();
            return;
        }
        
        view.drawGrid(gm.map);
        for(auto& c: gm.chars){ 
            if(c->alive) 
                view.drawChar(*c); 
        }
        if(scene==Scene::Resolve){ 
            view.drawAttacks(gm); 
        }

        bool warning = (shrinkWarningTimer>0.f);
        float timerPerc = max(0.f, 1.f - (phaseTime/phaseLimit));
        // Fixed: Chỉ hiển thị thông tin nhân vật nếu còn sống
        int activeId = -1;
        if(scene==Scene::Game && gm.activeIndex < (int)gm.chars.size() && gm.chars[gm.activeIndex]->alive) {
            activeId = gm.chars[gm.activeIndex]->id;
        }
        view.drawSidePanel(gm, secondsLeftShown, activeId, timerPerc, warning);

        string w = computeWinner();
        if(!w.empty()){
            view.drawWinnerOverlay(w);
        }

        view.win.display();
    }
};

int main(){
    auto& C = Config::I();
    sf::RenderWindow window(sf::VideoMode(sf::Vector2u(C.winW, C.winH)), "Clash of Apex");
    window.setFramerateLimit(60);

    Controller ctrl(window);

    sf::Clock clk;
    while(window.isOpen()){
        while(const auto e = window.pollEvent()){
            if(e->is<sf::Event::Closed>()) window.close();
            ctrl.handleEvent(*e);
        }
        float dt = clk.restart().asSeconds();
        ctrl.update(dt);
        ctrl.render();
    }
    return 0;
}