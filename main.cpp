#include "raylib.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

constexpr int W=1000, H=600;
constexpr float GROUND=480.0f;
constexpr int MAX_LEVEL=20;
enum Screen { MENU, PLAYING, PAUSED, SHOP, GAMEOVER };
enum Ability { FLIGHT, PHASE, HEALTH, SHIELD, MAGNET, DOUBLE_COIN, SLOW_TIME, DASH, REVIVE, LUCKY, DOUBLE_JUMP, ABILITY_COUNT };
struct SaveData {
    int64_t coins=0, bestScore=0;
    std::array<int32_t,ABILITY_COUNT> level{};
    std::array<int32_t,ABILITY_COUNT> charges{};
    std::array<int32_t,ABILITY_COUNT> purchases{};
    bool sound=true, particles=true;
};
struct SaveHeader { char magic[8]; uint32_t version; uint32_t size; uint64_t checksum; };
struct Obstacle { Rectangle rect; int type; };
struct Pickup { Vector2 pos; int type; float spin; };
struct Particle { Vector2 pos, vel; float life, maxLife; int size; };
struct AbilityInfo { const char* name; const char* key; int baseUpgrade, stepUpgrade, baseUses, stepUses; };

static const std::array<AbilityInfo,ABILITY_COUNT> INFO={{
 {"FLIGHT","Z",12,10,5,3},{"PHASE","X",14,11,6,4},{"HEALTH","C",12,12,5,3},
 {"SHIELD","V",10,8,5,3},{"MAGNET","B",10,8,5,3},{"DOUBLE COIN","N",12,10,6,4},
 {"SLOW TIME","M",13,10,6,4},{"DASH","SHIFT",12,9,5,3},{"REVIVE","AUTO",20,15,12,8},
 {"LUCKY DROP","PASSIVE",16,12,0,0},{"DOUBLE JUMP","SPACE",15,12,0,0}
}};
SaveData saveData;
Screen screen=MENU, previousScreen=MENU;
std::vector<Obstacle> obstacles;
std::vector<Pickup> pickups;
std::vector<Particle> particles;
float playerY=GROUND-55, velocityY=0, gameTime=0, obstacleTimer=0, obstacleSpeed=380;
std::array<float,ABILITY_COUNT> abilityTime{};
float hitInvuln=0, dashTime=0, shakeTime=0, dayTime=0;
int64_t score=0, coinsThisRun=0, lastCoinMark=0;
int hp=1,maxHP=1;
bool jumping=false, ducking=false, doubleJumpUsed=false, revived=false, saveBlocked=false;
float bgOffset=0, menuFade=0;

uint64_t HashBytes(const unsigned char* p,size_t n) {
    uint64_t h=1469598103934665603ULL;
    for(size_t i=0;i<n;i++){h^=p[i];h*=1099511628211ULL;}
    return h;
}
void XorBytes(unsigned char* p,size_t n) {
    uint32_t x=0xA7C39E51u;
    for(size_t i=0;i<n;i++){ x^=x<<13; x^=x>>17; x^=x<<5; p[i]^=static_cast<unsigned char>(x>>((i&3)*8)); }
}
bool ReadSave(const char* path,SaveData& out) {
    std::ifstream f(path,std::ios::binary);
    if(!f)return false;
    SaveHeader h{};
    f.read(reinterpret_cast<char*>(&h),sizeof(h));
    if(!f || std::memcmp(h.magic,"TREXREX",7)!=0 || h.version!=1 || h.size!=sizeof(SaveData))return false;
    SaveData d{};
    f.read(reinterpret_cast<char*>(&d),sizeof(d));
    if(!f)return false;
    XorBytes(reinterpret_cast<unsigned char*>(&d),sizeof(d));
    if(HashBytes(reinterpret_cast<const unsigned char*>(&d),sizeof(d))!=h.checksum)return false;
    d.coins=std::max<int64_t>(0,d.coins); d.bestScore=std::max<int64_t>(0,d.bestScore);
    for(int i=0;i<ABILITY_COUNT;i++){d.level[i]=std::clamp(d.level[i],0,MAX_LEVEL);d.charges[i]=std::clamp(d.charges[i],0,9999);d.purchases[i]=std::clamp(d.purchases[i],0,100000);}
    out=d; return true;
}
void SaveGame() {
    if(saveBlocked)return;
    SaveData d=saveData;
    SaveHeader h{}; std::memcpy(h.magic,"TREXREX",7);h.version=1;h.size=sizeof(SaveData);
    h.checksum=HashBytes(reinterpret_cast<const unsigned char*>(&d),sizeof(d));
    XorBytes(reinterpret_cast<unsigned char*>(&d),sizeof(d));
    const char* tmp="player.rex.tmp";
    {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);if(!f)return;f.write(reinterpret_cast<const char*>(&h),sizeof(h));f.write(reinterpret_cast<const char*>(&d),sizeof(d));if(!f)return;}
    std::remove("player.rex.bak");
    std::ifstream exists("player.rex",std::ios::binary);
    if(exists){exists.close();std::rename("player.rex","player.rex.bak");}
    if(std::rename(tmp,"player.rex")!=0) std::rename("player.rex.bak","player.rex");
}
void LoadGame() {
    SaveData loaded{};
    if(ReadSave("player.rex",loaded)){saveData=loaded;return;}
    std::ifstream primary("player.rex",std::ios::binary);
    if(primary.good()) saveBlocked=true; // Giữ nguyên file lỗi, không tự ghi đè.
    if(ReadSave("player.rex.bak",loaded)){saveData=loaded;return;}
    if(!saveBlocked){
        std::ifstream legacy("trex_save.txt");
        if(legacy){
            int c=0,b=0,fl=0,pl=0,hl=0,fc=0,pc=0,fp=0,pp=0;
            if(legacy>>c>>b>>fl>>pl>>hl){
                legacy>>fc; if(!legacy)fc=fl>0?1:0;
                legacy>>pc; if(!legacy)pc=pl>0?1:0;
                legacy>>fp; if(!legacy)fp=0;
                legacy>>pp; if(!legacy)pp=0;
                saveData.coins=std::max(0,c);saveData.bestScore=std::max(0,b);
                saveData.level[FLIGHT]=std::clamp(fl,0,MAX_LEVEL);
                saveData.level[PHASE]=std::clamp(pl,0,MAX_LEVEL);
                saveData.level[HEALTH]=std::clamp(hl,0,MAX_LEVEL);
                saveData.charges[FLIGHT]=std::max(0,fc);saveData.charges[PHASE]=std::max(0,pc);
                saveData.purchases[FLIGHT]=std::max(0,fp);saveData.purchases[PHASE]=std::max(0,pp);
                SaveGame();
            }
        }
    }
    // Save lỗi được giữ nguyên; không tự ghi đè.
}
int UpgradeCost(int a){return INFO[a].baseUpgrade+saveData.level[a]*INFO[a].stepUpgrade;}
int UsesCost(int a){return INFO[a].baseUses+saveData.purchases[a]*INFO[a].stepUses;}
float Duration(int a){float base= a==FLIGHT?3.0f:a==PHASE?2.5f:a==MAGNET?7.0f:a==DOUBLE_COIN?8.0f:a==SLOW_TIME?5.0f:a==SHIELD?0.0f:a==DASH?0.7f:0.0f;return base+std::max(0,saveData.level[a]-1)*(a==FLIGHT?1.2f:0.7f);}
float RandF(float a,float b){return a+(b-a)*GetRandomValue(0,10000)/10000.0f;}
void Burst(float x,float y,int count){
    if(!saveData.particles)return;
    for(int i=0;i<count&&particles.size()<220;i++){float a=RandF(0,6.283f),s=RandF(35,170);particles.push_back({{x,y},{cosf(a)*s,sinf(a)*s-35},RandF(.2f,.55f),.55f,GetRandomValue(2,5)});}
}
void ResetRun(){
    obstacles.clear();pickups.clear();particles.clear();abilityTime.fill(0);
    playerY=GROUND-55;velocityY=0;gameTime=0;obstacleTimer=.8f;obstacleSpeed=380;
    hitInvuln=dashTime=shakeTime=0;score=coinsThisRun=lastCoinMark=0;
    jumping=ducking=doubleJumpUsed=revived=false;maxHP=1+saveData.level[HEALTH];hp=maxHP;screen=PLAYING;
}
void SpawnObstacle(){
    int t=GetRandomValue(0,9);
    if(t<4)obstacles.push_back({{W+30,GROUND-45,24,45},0});
    else if(t<6)obstacles.push_back({{W+30,GROUND-70,34,70},1});
    else if(t<8)obstacles.push_back({{W+30,GROUND-30,34,30},2});
    else if(t==8)obstacles.push_back({{W+30,GROUND-24,48,24},3});
    else obstacles.push_back({{W+30,GROUND-38,55,38},4});
}
void SpawnPickup(){
    int t=GetRandomValue(0,5);
    pickups.push_back({{W+30,RandF(GROUND-145,GROUND-65)},t,0});
}
Rectangle PlayerRect(){return {110,playerY+(ducking?24:0),ducking?48.0f:45.0f,ducking?31.0f:55.0f};}
void Activate(int a){
    if(a==HEALTH){if(saveData.level[a]>0&&saveData.charges[a]>0&&hp<maxHP){saveData.charges[a]--;hp=std::min(maxHP,hp+1);Burst(132,playerY+25,18);SaveGame();}return;}
    if(a==DASH){if(saveData.level[a]>0&&saveData.charges[a]>0&&dashTime<=0){saveData.charges[a]--;dashTime=Duration(a);SaveGame();}return;}
    if(a==FLIGHT||a==PHASE||a==SHIELD||a==MAGNET||a==DOUBLE_COIN||a==SLOW_TIME){
        if(saveData.level[a]<=0||saveData.charges[a]<=0||abilityTime[a]>0)return;
        saveData.charges[a]--;
        abilityTime[a]=(a==SHIELD?20.0f:Duration(a));
        Burst(132,playerY+25,12);SaveGame();
    }
}
void BuyUpgrade(int a){
    if(saveData.level[a]>=MAX_LEVEL)return;
    int cost=UpgradeCost(a);if(saveData.coins<cost)return;
    bool first=saveData.level[a]==0;saveData.coins-=cost;saveData.level[a]++;
    if(first && (a==FLIGHT||a==PHASE||a==HEALTH||a==SHIELD||a==MAGNET||a==DOUBLE_COIN||a==SLOW_TIME||a==DASH||a==REVIVE))saveData.charges[a]=1;
    if(a==HEALTH){maxHP=1+saveData.level[a];if(screen==PLAYING||screen==PAUSED)hp=std::min(maxHP,hp+1);}
    SaveGame();
}
void BuyUses(int a){
    if(saveData.level[a]<=0||saveData.charges[a]>=9999)return;
    int c=UsesCost(a);if(saveData.coins<c)return;
    saveData.coins-=c;saveData.charges[a]++;saveData.purchases[a]++;SaveGame();
}
bool Button(const char* text,Rectangle r){
    bool hover=CheckCollisionPointRec(GetMousePosition(),r);
    DrawRectangleRec(r,hover?BLACK:WHITE);DrawRectangleLinesEx(r,2,BLACK);
    DrawText(text,(int)(r.x+(r.width-MeasureText(text,17))/2),(int)r.y+12,17,hover?WHITE:BLACK);
    return hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
void DrawDinosaur(){
    int x=110,y=(int)playerY; bool blink=hitInvuln>0&&((int)(GetTime()*14)%2==0);
    if(blink)return;
    // Silhouette pixel-art: tail, torso, neck, skull, jaw, teeth and claws.
    DrawRectangle(x+3,y+27,13,12,BLACK);DrawTriangle({(float)x+3,(float)y+29},{(float)x-8,(float)y+39},{(float)x+3,(float)y+41},BLACK);
    DrawRectangle(x+12,y+20,29,31,BLACK);DrawRectangle(x+31,y+9,17,24,BLACK);
    DrawRectangle(x+39,y+1,24,20,BLACK);DrawRectangle(x+54,y+13,13,8,BLACK);
    DrawRectangle(x+48,y+7,4,4,WHITE);DrawRectangle(x+58,y+21,3,3,WHITE);
    DrawRectangle(x+57,y+24,4,3,BLACK);DrawRectangle(x+61,y+24,3,3,WHITE);
    DrawRectangle(x+20,y+48,9,7,BLACK);DrawRectangle(x+34,y+48,9,7,BLACK);
    int frame=(int)(gameTime*13)%2;
    if(abilityTime[FLIGHT]>0){DrawTriangle({(float)x+23,(float)y+30},{(float)x+4,(float)y+17},{(float)x+30,(float)y+25},BLACK);}
    else if(jumping){DrawRectangle(x+20,y+48,7,4,BLACK);DrawRectangle(x+35,y+48,7,4,BLACK);}
    else if(frame==0){DrawRectangle(x+17,y+52,6,9,BLACK);DrawRectangle(x+36,y+52,6,5,BLACK);DrawRectangle(x+14,y+59,12,3,BLACK);DrawRectangle(x+34,y+56,12,3,BLACK);}
    else{DrawRectangle(x+18,y+52,6,5,BLACK);DrawRectangle(x+35,y+52,6,9,BLACK);DrawRectangle(x+15,y+56,12,3,BLACK);DrawRectangle(x+33,y+59,12,3,BLACK);}
    if(abilityTime[PHASE]>0)DrawRectangleLines(x-5,y-5,76,72,BLACK);
    if(hitInvuln>0)DrawCircleLines(x+32,y+29,39,BLACK);
}
void DrawBackground(){
    ClearBackground(WHITE);
    float night=fabsf(sinf(dayTime*.035f));
    if(night>.62f){DrawCircle(790,92,24,BLACK);DrawCircle(800,83,21,WHITE);for(int i=0;i<9;i++)DrawPixel((i*97+33)%W,(i*53+28)%250,BLACK);}
    else{DrawCircle(790,92,25,BLACK);DrawCircle(790,92,19,WHITE);}
    // layered mountains, black outlines and white cutouts
    for(int layer=0;layer<2;layer++){
        float off=fmodf(bgOffset*(layer?0.16f:0.30f),420);
        for(int i=-1;i<4;i++){float x=i*420-off;float base=GROUND-75+layer*27;
            DrawTriangle({x,base},{x+205,base-100+layer*25},{x+420,base},BLACK);
            DrawTriangle({x+145,base-29},{x+205,base-100+layer*25},{x+265,base-29},WHITE);
        }
    }
    for(int i=0;i<4;i++){float x=fmodf(i*290-bgOffset*.12f+1300,1300)-150;float y=85+(i%3)*42;DrawRectangle((int)x,(int)y,34,5,BLACK);DrawRectangle((int)x+9,(int)y-5,22,5,BLACK);DrawRectangle((int)x+17,(int)y+5,25,4,BLACK);}
    DrawLine(0,(int)GROUND,W,(int)GROUND,BLACK);
    for(int i=0;i<18;i++){float x=fmodf(i*83-bgOffset+2000,1100)-50;DrawLine((int)x,GROUND+8,(int)x+5+(i%4),GROUND+8,BLACK);}
    DrawText("1-BIT DESERT",W-160,H-28,12,BLACK);
}
void DrawObstacle(const Obstacle& o){
    int x=(int)o.rect.x,y=(int)o.rect.y;
    if(o.type<=1){
        DrawRectangle(x+8,y,12,(int)o.rect.height,BLACK);DrawRectangle(x,y+12,29,11,BLACK);DrawRectangle(x+2,y+6,8,18,BLACK);
        DrawRectangle(x+20,y+24,9,9,BLACK);DrawRectangle(x+12,y+5,4,5,WHITE);
    }else if(o.type==2){DrawTriangle({(float)x,(float)y+30},{(float)x+14,(float)y},{(float)x+34,(float)y+30},BLACK);DrawLine(x+12,y+23,x+22,y+15,WHITE);}
    else if(o.type==3){DrawRectangle(x,y+7,48,17,BLACK);DrawLine(x+14,y+8,x+21,y+20,WHITE);DrawLine(x+22,y+20,x+30,y+8,WHITE);}
    else{DrawRectangle(x+4,y+12,47,26,BLACK);DrawTriangle({(float)x+4,(float)y+12},{(float)x+18,(float)y},{(float)x+25,(float)y+12},BLACK);DrawRectangle(x+13,y+20,4,4,WHITE);DrawRectangle(x+34,y+20,4,4,WHITE);}
}
void DrawItems(){
    for(const auto& p:pickups){int x=(int)p.pos.x,y=(int)p.pos.y;DrawCircle(x,y,10,BLACK);DrawCircle(x,y,6,WHITE);DrawText(p.type==0?"C":p.type==1?"S":p.type==2?"M":p.type==3?"2":"+",x-4,y-7,13,BLACK);}
}
void DrawParticles(){for(const auto& p:particles)DrawRectangle((int)p.pos.x,(int)p.pos.y,p.size,p.size,BLACK);}
void DrawHUD(){
    DrawText(TextFormat("SCORE %lld",(long long)score),22,18,21,BLACK);
    DrawText(TextFormat("BEST %lld",(long long)saveData.bestScore),22,45,16,BLACK);
    DrawText(TextFormat("COINS %lld",(long long)saveData.coins),22,67,17,BLACK);
    DrawText(TextFormat("HP %d/%d",hp,maxHP),850,18,19,BLACK);
    for(int a=0;a<=SLOW_TIME;a++){int y=105+a*21;DrawText(TextFormat("%s[%s] %d  %.1f",INFO[a].name,INFO[a].key,saveData.charges[a],abilityTime[a]),22,y,14,BLACK);}
    if(dashTime>0)DrawText(TextFormat("DASH %.1f",dashTime),850,48,16,BLACK);
    if(hitInvuln>0)DrawText("PROTECTED",850,72,14,BLACK);
    DrawText("SPACE JUMP | SHIFT DASH | TAB SHOP | ESC PAUSE",245,565,14,BLACK);
}
void DrawShop(){
    DrawText("UPGRADE SHOP",360,12,34,BLACK);DrawText(TextFormat("COINS: %lld",(long long)saveData.coins),420,49,18,BLACK);
    const int startY=82,rowH=43;
    for(int a=0;a<ABILITY_COUNT;a++){
        int col=a%2,row=a/2,x=35+col*480,y=startY+row*rowH;
        DrawRectangleLines(x,y,450,38,BLACK);
        DrawText(INFO[a].name,x+8,y+4,16,BLACK);
        DrawText(TextFormat("LV %d  USE %d",saveData.level[a],saveData.charges[a]),x+8,y+22,11,BLACK);
        if(Button(TextFormat("UP %d",UpgradeCost(a)),{x+205.0f,y+4.0f,105,30}))BuyUpgrade(a);
        if(INFO[a].baseUses>0 && Button(TextFormat("+USE %d",UsesCost(a)),{x+322.0f,y+4.0f,112,30}))BuyUses(a);
    }
    if(Button("BACK",{390,550,220,38}))screen=previousScreen;
}
void UpdateParticles(float dt){
    for(auto& p:particles){p.life-=dt;p.pos.x+=p.vel.x*dt;p.pos.y+=p.vel.y*dt;p.vel.y+=360*dt;}
    particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle&p){return p.life<=0;}),particles.end());
}
void UpdateAbilities(float dt){
    for(int a=0;a<ABILITY_COUNT;a++)abilityTime[a]=std::max(0.0f,abilityTime[a]-dt);
    hitInvuln=std::max(0.0f,hitInvuln-dt);dashTime=std::max(0.0f,dashTime-dt);shakeTime=std::max(0.0f,shakeTime-dt);
    if(IsKeyPressed(KEY_Z)) Activate(FLIGHT);
    if(IsKeyPressed(KEY_X)) Activate(PHASE);
    if(IsKeyPressed(KEY_C)) Activate(HEALTH);
    if(IsKeyPressed(KEY_V)) Activate(SHIELD);
    if(IsKeyPressed(KEY_B)) Activate(MAGNET);
    if(IsKeyPressed(KEY_N)) Activate(DOUBLE_COIN);
    if(IsKeyPressed(KEY_M)) Activate(SLOW_TIME);
    if(IsKeyPressed(KEY_LEFT_SHIFT)||IsKeyPressed(KEY_RIGHT_SHIFT))Activate(DASH);
}
void UpdateGame(float dt){
    gameTime+=dt;dayTime+=dt;bgOffset+=obstacleSpeed*dt;
    score=(int64_t)(gameTime*10.0);int64_t mark=score/10;
    if(mark>lastCoinMark){int64_t gain=mark-lastCoinMark;if(abilityTime[DOUBLE_COIN]>0)gain*=2;saveData.coins+=gain;coinsThisRun+=gain;lastCoinMark=mark;}
    obstacleSpeed=std::min(850.0f,380.0f+gameTime*4.2f);
    UpdateAbilities(dt);
    ducking=IsKeyDown(KEY_DOWN)||IsKeyDown(KEY_S);
    if(abilityTime[FLIGHT]>0){playerY=GROUND-160;velocityY=0;jumping=false;}
    else{
        if((IsKeyPressed(KEY_SPACE)||IsKeyPressed(KEY_UP))){
            if(!jumping){velocityY=-680;jumping=true;doubleJumpUsed=false;Burst(130,GROUND,5);}
            else if(!doubleJumpUsed&&saveData.level[DOUBLE_JUMP]>0){velocityY=-610;doubleJumpUsed=true;Burst(130,playerY+50,8);}
        }
        velocityY+=1700*dt;playerY+=velocityY*dt;
        if(playerY>=GROUND-55){if(jumping&&velocityY>100)Burst(130,GROUND,7);playerY=GROUND-55;velocityY=0;jumping=false;doubleJumpUsed=false;}
    }
    float slow=abilityTime[SLOW_TIME]>0?.48f:1.0f;
    obstacleTimer-=dt;
    if(obstacleTimer<=0){SpawnObstacle();obstacleTimer=RandF(1.0f,1.8f)*(380.0f/obstacleSpeed);}
    if(GetRandomValue(0,1000)<(saveData.level[LUCKY]>0?3+saveData.level[LUCKY]*2:1))SpawnPickup();
    for(auto& o:obstacles)o.rect.x-=(obstacleSpeed*slow+(dashTime>0?260:0))*dt;
    for(auto& p:pickups){p.pos.x-=obstacleSpeed*slow*dt;p.spin+=dt*5;if(abilityTime[MAGNET]>0&&fabsf(p.pos.x-132)<210&&fabsf(p.pos.y-(playerY+25))<150){p.pos.x-=220*dt;p.pos.y+=(playerY+25-p.pos.y)*dt*3;}}
    obstacles.erase(std::remove_if(obstacles.begin(),obstacles.end(),[](const Obstacle&o){return o.rect.x+o.rect.width<0;}),obstacles.end());
    Rectangle pr=PlayerRect();
    for(auto it=pickups.begin();it!=pickups.end();){Rectangle r={it->pos.x-10,it->pos.y-10,20,20};if(CheckCollisionRecs(pr,r)){if(it->type==0){saveData.coins+=abilityTime[DOUBLE_COIN]>0?4:2;coinsThisRun+=abilityTime[DOUBLE_COIN]>0?4:2;}else if(it->type==1)hitInvuln=2;else if(it->type==2)abilityTime[MAGNET]=Duration(MAGNET);else if(it->type==3)abilityTime[DOUBLE_COIN]=Duration(DOUBLE_COIN);else hp=std::min(maxHP,hp+1);Burst(it->pos.x,it->pos.y,14);it=pickups.erase(it);}else ++it;}
    if(abilityTime[PHASE]<=0&&hitInvuln<=0){
        for(auto it=obstacles.begin();it!=obstacles.end();++it)if(CheckCollisionRecs(pr,it->rect)){
            obstacles.erase(it);shakeTime=.18f;
            if(abilityTime[SHIELD]>0){abilityTime[SHIELD]=0;hitInvuln=1.0f;}
            else if(hp>1){hp--;hitInvuln=1.1f;}
            else if(!revived&&saveData.charges[REVIVE]>0&&saveData.level[REVIVE]>0){revived=true;saveData.charges[REVIVE]--;hp=1;hitInvuln=2.0f;SaveGame();}
            else{hp=0;saveData.bestScore=std::max(saveData.bestScore,score);SaveGame();screen=GAMEOVER;}
            Burst(132,playerY+25,25);break;
        }
    }
    UpdateParticles(dt);
}
int main(){
    InitWindow(W,H,"T-Rex Runner - 1BIT");SetTargetFPS(60);SetExitKey(KEY_NULL);LoadGame();
    while(!WindowShouldClose()){
        float dt=std::min(GetFrameTime(),.033f);menuFade=std::min(1.0f,menuFade+dt*2);
        if(screen==PLAYING){
            if(IsKeyPressed(KEY_ESCAPE))screen=PAUSED;
            if(IsKeyPressed(KEY_TAB)){previousScreen=PLAYING;screen=SHOP;}
            if(screen==PLAYING)UpdateGame(dt);
        }else if(screen==PAUSED&&IsKeyPressed(KEY_ESCAPE))screen=PLAYING;
        BeginDrawing();DrawBackground();
        if(screen==MENU){
            DrawText("T-REX RUNNER",310,95,48,BLACK);DrawText("1-BIT ENDLESS SURVIVAL",360,150,19,BLACK);
            DrawText(TextFormat("BEST SCORE: %lld",(long long)saveData.bestScore),400,215,20,BLACK);
            DrawText(TextFormat("COINS: %lld",(long long)saveData.coins),430,245,20,BLACK);
            if(Button("PLAY",{390,310,220,48}))ResetRun();
            if(Button("SHOP",{390,375,220,48})){previousScreen=MENU;screen=SHOP;}
            DrawText("Z X C V B N M = ABILITIES",355,465,17,BLACK);
        }else if(screen==PLAYING){
            DrawHUD();for(const auto&o:obstacles)DrawObstacle(o);DrawItems();DrawDinosaur();DrawParticles();
        }else if(screen==PAUSED){
            DrawText("PAUSED",400,120,45,BLACK);
            if(Button("RESUME",{390,220,220,48}))screen=PLAYING;
            if(Button("SHOP",{390,290,220,48})){previousScreen=PAUSED;screen=SHOP;}
            if(Button("MENU",{390,360,220,48}))screen=MENU;
        }else if(screen==SHOP)DrawShop();
        else if(screen==GAMEOVER){
            DrawText("GAME OVER",355,100,48,BLACK);DrawText(TextFormat("SCORE: %lld",(long long)score),420,175,24,BLACK);
            DrawText(TextFormat("BEST: %lld",(long long)saveData.bestScore),425,210,20,BLACK);
            DrawText(TextFormat("COINS EARNED: %lld",(long long)coinsThisRun),380,245,20,BLACK);
            if(Button("RETRY",{390,310,220,45}))ResetRun();
            if(Button("SHOP",{390,370,220,45})){previousScreen=GAMEOVER;screen=SHOP;}
            if(Button("MENU",{390,430,220,45}))screen=MENU;
        }
        EndDrawing();
    }
    SaveGame();CloseWindow();return 0;
}
