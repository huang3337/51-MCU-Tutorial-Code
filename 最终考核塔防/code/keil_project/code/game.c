
// 塔防游戏逻辑、渲染与高分存取
// 主循环：扫键后 Game_HandleInput，再 Game_Update。
// g_tick_flag 每约 100ms 置位时，PLAYING 下调用 Game_UpdatePlaying：
// 经济 -> 植物 -> 僵尸 -> 子弹 -> 碰撞 -> 波次；最后按 dirty_rows 刷新 LCD。

#include "game.h"
#include <string.h>

// ---- 全局变量 ----

xdata GameState g_game;              // 整局状态（大结构体放 xdata）；片外RAM
volatile uint8_t g_tick_flag = 0;    // Timer0 每 100ms 置 1，主循环清零后跑一局逻辑
xdata uint16_t g_high_scores[3] = {0, 0, 0}; // [0/1/2] = Easy/Normal/Hard 最高分；片外RAM

// 显示行缓冲与合成用编码表
static uint8_t idata s_buf[17];       // 16 字符 + '\0'；LCD 行显示与临时格式化缓冲；片内RAM
static uint8_t xdata entity_map[16];  // 当前这条轨道（16个显示列）上“僵尸、子弹、叠加层”的编码；0空 1普僵 2快僵 3子弹 4普+弹 5快+弹；片外RAM

// 出怪：Rand8 线性同余；s_lane_rr 与随机值叠加做三道轮转
static uint8_t s_spawn_prng;
static uint8_t s_lane_rr;

#if USE_24C02_EEPROM
// 高分区起始地址；读写通过本工程 I2C.c / AT24C02.c
#include "AT24C02.h"
#define EE_SCORE_BASE 0x10  //高分区起始地址
#endif

// ---- 波次与随机出怪 ----

// 波次从至少为 1 起算时本波僵尸数量；参数为当前波次，返回本波僵尸数量
static uint8_t Wave_ZombieCount(uint8_t wave_1based)
{
    uint8_t idx;

    if (wave_1based == 0) {//如果波次为0，则返回0
        return 0;
    }
    idx = (uint8_t)(wave_1based - 1u);
    // 第 1 波 3 只，每波 +1，到第12波时，数量达到最大值14只，后续波次数量不再增加
    if (idx > 11u) {
        idx = 11u;
    }
    return (uint8_t)(3u + idx);
}

static void Spawn_ResetRng(void)//初始化随机值和轮转偏移
{
    s_spawn_prng = 0xA5u;
    s_lane_rr = 0;
}

static uint8_t Rand8(void)//生成随机值
{
    s_spawn_prng = (uint8_t)(s_spawn_prng * 5u + 7u);//线性同余，随便给的两个数，最后对256取模
    return s_spawn_prng;
}

static uint8_t PickSpawnLane(void)//选轨
{//r 负责 随机值，s_lane_rr 负责 轮转偏移；先 (s_lane_rr + r) % 3 定 lane，再更新 s_lane_rr，让下一次随机结果在三条轨上更不容易扎堆
    uint8_t r;
    uint8_t lane;
    r = (uint8_t)(Rand8() % 3u);//随机值，对3取模，得到0，1，2
    lane = (uint8_t)((s_lane_rr + r) % 3u);//轮转偏移，加上随机值，对3取模，得到0，1，2
    s_lane_rr = (uint8_t)((s_lane_rr + 1u) % 3u);//轮转偏移，每次加1，对3取模，得到0，1，2
    return lane;
}

// 本波第 1、3、5… 只为快僵；spawns_this_wave 在成功生成后才加，此处为生成前计数
static uint8_t PickSpawnType(void)
{
    return (g_game.spawns_this_wave & 1u) == 0u ? ZOMBIE_FAST : ZOMBIE_NORMAL;
}

// ---- 工具 ----

// 轻量格式化：把数值转为固定 3 位十进制字符串（000~999）
static void Format_U16_3Digits(uint8_t *buf, uint16_t value)
{
    value %= 1000u;
    buf[0] = (uint8_t)('0' + (value / 100u));
    buf[1] = (uint8_t)('0' + ((value / 10u) % 10u));
    buf[2] = (uint8_t)('0' + (value % 10u));
    buf[3] = '\0';
}

uint8_t Get_PlantCost(uint8_t type)
{
    switch (type) {
        case PLANT_NUT:     return COST_NUT;
        case PLANT_SHOOTER: return COST_SHOOTER;
        case PLANT_BANK:    return COST_BANK;
        default:            return 0;
    }
}

uint8_t Get_PlantHP(uint8_t type)
{
    switch (type) {
        case PLANT_NUT:     return HP_NUT;
        case PLANT_SHOOTER: return HP_SHOOTER;
        case PLANT_BANK:    return HP_BANK;
        default:            return 0;
    }
}

uint8_t Get_ZombieHP(uint8_t type)
{
    return (type == ZOMBIE_FAST) ? HP_ZOMBIE_FAST : HP_ZOMBIE_NORMAL;
}

uint8_t Get_ZombieSpeed(uint8_t type)
{
    // 难度只改总波次与每波数量，不改移速与 HP
    return (type == ZOMBIE_FAST) ? SPEED_ZOMBIE_FAST : SPEED_ZOMBIE_NORMAL;
}

uint8_t Get_ZombieDamage(uint8_t type)
{
    return (type == ZOMBIE_FAST) ? DAMAGE_ZOMBIE_FAST : DAMAGE_ZOMBIE_NORMAL;
}

// ---- 初始化 ----

void Game_Init(void)
{
    Buzzer_Init();
    g_game.state = STATE_START;
    g_game.difficulty = DIFF_NORMAL;
    Load_HighScores();
    g_game.menu_page = 0;
    Render_StartPage(0);
}

void Game_Start(uint8_t difficulty)//开始游戏，重置游戏状态，并渲染游戏界面
{
    g_game.state = STATE_PLAYING;
    g_game.difficulty = difficulty;
    g_game.current_wave = 0;
    g_game.game_ticks = 0;
    g_game.game_seconds = 0;
    g_game.game_over_reason = 0;//游戏结束原因，0表示正常，1表示失败，2表示通关
    
    g_game.gold = INITIAL_GOLD;
    
    g_game.score = 0;
    
    switch (difficulty) {
        case DIFF_EASY:   g_game.total_waves = WAVE_COUNT_EASY;   break;
        case DIFF_NORMAL: g_game.total_waves = WAVE_COUNT_NORMAL; break;
        case DIFF_HARD:   g_game.total_waves = WAVE_COUNT_HARD;   break;
        default:          g_game.total_waves = WAVE_COUNT_NORMAL; break;
    }
    
    g_game.wave_timer = 0;
    g_game.zombies_to_spawn = 0;
    g_game.spawn_timer = 0;
    g_game.spawns_this_wave = 0;
    
    g_game.cursor_lane = 1;
    g_game.cursor_col = 0;
    g_game.selected_plant = PLANT_NONE;
    
    memset(g_game.plants, 0, sizeof(g_game.plants));   // 初始化植物池
    memset(g_game.zombies, 0, sizeof(g_game.zombies)); // 初始化僵尸池
    memset(g_game.bullets, 0, sizeof(g_game.bullets)); // 初始化子弹池
    memset(g_game.grid, 0, sizeof(g_game.grid));       // 初始化网格
    
    g_game.dirty_rows = 0x0F;  // 顶栏 + 三道全刷
    
    Spawn_ResetRng();
    Render_Playing();//渲染游戏界面
}

void Game_Reset(void)
{
    Game_Start(g_game.difficulty);
}

// ---- 植物 ----

Plant* Find_Plant(uint8_t lane, uint8_t plant_col)//通过网格映射查植物指针
{
    uint8_t idx;
    idx = g_game.grid[lane][plant_col];//读取网格索引
    if (idx == 0) {//如果网格索引为0，表示该格没有植物
        return (Plant*)0;//返回空指针
    }
    return &g_game.plants[idx - 1];//返回植物指针
}

uint8_t Place_Plant(uint8_t lane, uint8_t plant_col, uint8_t type)
{
    uint8_t i;
    uint8_t cost;
    
    if (g_game.grid[lane][plant_col] != 0) {//如果网格索引不为0，表示该格有植物
        return 0;
    }
    
    cost = Get_PlantCost(type);
    if (g_game.gold < cost) {//如果金币不足
        return 0;
    }
    
    for (i = 0; i < MAX_PLANTS; i++) {
        if (g_game.plants[i].type == PLANT_NONE) {//如果植物槽位为空
            g_game.gold -= cost;//扣除植物花费
            g_game.plants[i].type = type;
            g_game.plants[i].lane = lane;
            g_game.plants[i].plant_col = plant_col;//植物列
            g_game.plants[i].hp = Get_PlantHP(type);//植物血量
            g_game.plants[i].timer = 0;//植物计时
            g_game.grid[lane][plant_col] = (uint8_t)(i + 1u);//植物槽位索引
            g_game.dirty_rows |= (uint8_t)(1u << (lane + 1u));//置该轨脏；轨道号0~2对应bit1~3，即1左移lane+1位
            return 1;
        }
    }
    
    return 0;//植物池满
}

void Remove_Plant(uint8_t lane, uint8_t plant_col)
{
    uint8_t idx;
    Plant *p;
    
    idx = g_game.grid[lane][plant_col];//读取网格索引
    if (idx == 0) {//如果网格索引为0，表示该格没有植物
        return;
    }
    
    p = &g_game.plants[idx - 1];//读取植物指针
    p->type = PLANT_NONE;//植物类型设为空
    g_game.grid[lane][plant_col] = 0;//网格索引设为0
    g_game.dirty_rows |= (uint8_t)(1u << (lane + 1u));//置该轨脏
}//移除植物，不返还金币

// ---- 僵尸 ----

uint8_t Spawn_Zombie(uint8_t lane, uint8_t type)
{
    uint8_t i;
    
    for (i = 0; i < MAX_ZOMBIES; i++) {
        if (g_game.zombies[i].type == ZOMBIE_NONE) {
            g_game.zombies[i].type = type;
            g_game.zombies[i].lane = lane;
            g_game.zombies[i].display_pos = GAME_DISPLAY_COLS - 1;  // 右侧入场
            g_game.zombies[i].hp = Get_ZombieHP(type);
            g_game.zombies[i].move_timer = Get_ZombieSpeed(type);
            g_game.dirty_rows |= (uint8_t)(1u << (lane + 1u));
            return 1;
        }
    }
    return 0;
}

void Kill_Zombie(uint8_t index)
{
    uint8_t lane;
    Zombie *z = &g_game.zombies[index];
    
    if (z->type == ZOMBIE_FAST) {
        g_game.gold += KILL_REWARD_FAST;
        g_game.score += KILL_REWARD_FAST;
    } else {
        g_game.gold += KILL_REWARD_NORMAL;
        g_game.score += KILL_REWARD_NORMAL;
    }
    
    lane = z->lane;
    z->type = ZOMBIE_NONE;
    g_game.dirty_rows |= (uint8_t)(1u << (lane + 1u));
}

// ---- 子弹 ----

uint8_t Spawn_Bullet(uint8_t lane, uint8_t plant_col)
{
    uint8_t i;
    
    for (i = 0; i < MAX_BULLETS; i++) {
        if (g_game.bullets[i].active == 0) {//如果子弹不活跃，则重置子弹数据
            g_game.bullets[i].lane = lane;//子弹轨道
            g_game.bullets[i].display_pos = (uint8_t)(plant_col * 2u + 1u);  // 与 16 列显示对齐
            g_game.bullets[i].active = 1;//子弹活跃
            return 1;
        }
    }
    return 0;
}

// ---- 主更新 ----
//主更新，每约100ms置位一次，如果游戏状态为PLAYING，则调用Game_UpdatePlaying进行一帧对战模拟；如果游戏状态为PLAYING且有脏行，则按脏行刷新显示
void Game_Update(void)
{
    if (g_tick_flag) {
        g_tick_flag = 0;
        
        if (g_game.state == STATE_PLAYING) {
            Game_UpdatePlaying();
        }
    }
    else if (g_game.state == STATE_PLAYING && g_game.dirty_rows) {//如果g_tick_flag为0且游戏状态为PLAYING且有脏行
        if (g_game.dirty_rows & 0x01) {
            Render_StatusBar();
            g_game.dirty_rows &= (uint8_t)~0x01;
        }
        if (g_game.dirty_rows & 0x02) {
            Render_Lane(0);
        }
        if (g_game.dirty_rows & 0x04) {
            Render_Lane(1);
        }
        if (g_game.dirty_rows & 0x08) {
            Render_Lane(2);
        }
        g_game.dirty_rows = 0;
    }
}

void Game_UpdatePlaying(void)//一帧对战模拟
{
    g_game.game_ticks++;//游戏计时器加1
    if (g_game.game_ticks % 10u == 0u) {
        g_game.game_seconds++;  // 与 100ms tick 配合约 10 次为 1s
    }
    Update_Economy();//经济更新
    Update_Plants();//植物更新
    Update_Zombies();//僵尸更新
    Update_Bullets();//子弹更新
    Check_Collisions();//碰撞检测
    Update_Waves();//波次更新
    
    // 1 失守 2 通关；破纪录进 HIGHSCORE，否则 GAMEOVER
    if (g_game.game_over_reason != 0) {
        if (Check_And_SaveScore()) {
            g_game.state = STATE_HIGHSCORE;
            Buzzer_WaitDone();
            Render_HighScore();
        } else {
            g_game.state = STATE_GAMEOVER;
            Render_GameOver();
        }
        return;
    }
    
    g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));  // 光标行闪烁
    
    // dirty_rows：bit0 顶栏，bit1~3 三道
    if (g_game.dirty_rows & 0x01) {
        Render_StatusBar();
        g_game.dirty_rows &= (uint8_t)~0x01;
    }
    if (g_game.dirty_rows & 0x02) {
        Render_Lane(0);
    }
    if (g_game.dirty_rows & 0x04) {
        Render_Lane(1);
    }
    if (g_game.dirty_rows & 0x08) {
        Render_Lane(2);
    }
    g_game.dirty_rows = 0;
}

void Update_Economy(void)//经济更新,每10tick增加GOLD_PER_TICK，并置状态栏脏位
{
    uint8_t inc;
    if (g_game.game_ticks % 10u == 0u) {
        inc = GOLD_PER_TICK;
        g_game.gold += inc;
        g_game.dirty_rows |= 0x01;
    }
}

void Update_Plants(void)//植物更新,推进植物行为计时与效果
{
    uint8_t i, j;
    uint8_t has_target;
    Plant *p;
    
    for (i = 0; i < MAX_PLANTS; i++) {
        p = &g_game.plants[i];
        if (p->type == PLANT_NONE) {//如果植物槽位为空，则跳过
            continue;
        }
        
        p->timer++;//植物计时器加1
        //射手植物
        if (p->type == PLANT_SHOOTER && p->timer >= SHOOTER_INTERVAL) {
            p->timer = 0;
            has_target = 0;//是否有目标
            for (j = 0; j < MAX_ZOMBIES; j++) {
                if (g_game.zombies[j].type != ZOMBIE_NONE &&
                    g_game.zombies[j].lane == p->lane) {
                    has_target = 1;
                    break;
                }
            }
            if (has_target) {
                Spawn_Bullet(p->lane, p->plant_col);
                g_game.dirty_rows |= (uint8_t)(1u << (p->lane + 1u));
            }
        }
        //金库植物
        if (p->type == PLANT_BANK && p->timer >= BANK_INTERVAL) {
            p->timer = 0;
            g_game.gold += BANK_INCOME;
            g_game.dirty_rows |= 0x01;
        }
    }
}

void Update_Zombies(void)//僵尸更新,推进僵尸移动与啃咬
{
    uint8_t i;
    uint8_t plant_col_from_pos;//当前僵尸所在的植物列
    Zombie *z;//当前僵尸指针
    Plant *p;//当前僵尸前方的植物指针
    uint8_t dmg;//僵尸伤害
    uint8_t spd;//僵尸速度值，代表该僵尸的“动作间隔”（移动、啃咬）
    
    for (i = 0; i < MAX_ZOMBIES; i++) {
        z = &g_game.zombies[i];
        if (z->type == ZOMBIE_NONE) {
            continue;
        }
        
        plant_col_from_pos = (uint8_t)(z->display_pos / 2u);//由显示列换算到植物列
        p = (Plant*)0;//初始化植物指针为空
        if (plant_col_from_pos < GAME_COLS) {//如果当前僵尸所在的植物列小于游戏列数（8），则查找当前僵尸前方的植物
            p = Find_Plant(z->lane, plant_col_from_pos);//查找当前僵尸前方的植物
        }
        
        spd = Get_ZombieSpeed(z->type);//获取僵尸速度值
        dmg = Get_ZombieDamage(z->type);//获取僵尸伤害
        
        if (p != (Plant*)0) {//如果当前僵尸前方的植物指针不为空，则进行啃咬
            if (z->move_timer > 0) {//如果僵尸移动计时器大于0，则移动计时器减1
                z->move_timer--;
            }
            if (z->move_timer == 0) {//如果僵尸移动计时器为0，则进行啃咬
                z->move_timer = spd;
                // dmg >= hp 时避免 uint8 减法下溢
                if (p->hp > dmg) {
                    p->hp = (uint8_t)(p->hp - dmg);
                } else {
                    p->hp = 0;
                }
                if (p->hp == 0) {
                    Remove_Plant(z->lane, plant_col_from_pos);
                }
                g_game.dirty_rows |= (uint8_t)(1u << (z->lane + 1u));
            }
        } else {//如果当前僵尸前方的植物指针为空，则进行移动
            if (z->move_timer > 0) {
                z->move_timer--;
            }
            if (z->move_timer == 0) {
                z->move_timer = spd;
                z->display_pos--;//僵尸显示列左移一格
                g_game.dirty_rows |= (uint8_t)(1u << (z->lane + 1u));
                
                if (z->display_pos == 0) {//如果僵尸移出显示范围，则游戏失败
                    g_game.game_over_reason = 1;
                    return;
                }
            }
        }
    }
}

void Update_Bullets(void)//子弹更新,推进子弹飞行
{
    uint8_t i;
    Bullet *b;//当前子弹指针
    
    for (i = 0; i < MAX_BULLETS; i++) {
        b = &g_game.bullets[i];//获取当前子弹指针
        if (b->active == 0) {//如果子弹不活跃，则跳过
            continue; 
        }
        
        b->display_pos++;//子弹显示列右移一格
        if (b->display_pos >= GAME_DISPLAY_COLS) {//如果子弹移出显示范围，则子弹失活
            b->active = 0;
        }
        g_game.dirty_rows |= (uint8_t)(1u << (b->lane + 1u));
    }
}

void Check_Collisions(void)//碰撞检测,处理子弹与僵尸碰撞
{
    uint8_t i, j;
    Bullet *b;//当前子弹指针
    Zombie *z;//当前僵尸指针
    
    for (i = 0; i < MAX_BULLETS; i++) {//遍历子弹池
        b = &g_game.bullets[i];
        if (b->active == 0) {
            continue;
        }
        
        for (j = 0; j < MAX_ZOMBIES; j++) {//遍历僵尸池
            z = &g_game.zombies[j];
            if (z->type == ZOMBIE_NONE) {//如果僵尸槽位为空，则跳过
                continue;
            }
            if (z->lane != b->lane) {//如果僵尸轨道与子弹轨道不同，则跳过
                continue;
            }
            
            if (b->display_pos == z->display_pos || b->display_pos == (uint8_t)(z->display_pos + 1u)) {//如果子弹位置与僵尸位置相等或子弹在僵尸右边一格，则发生碰撞
                b->active = 0;
                if (z->hp > BULLET_DAMAGE) {//如果僵尸血量大于子弹伤害，则僵尸血量减去子弹伤害
                    z->hp = (uint8_t)(z->hp - BULLET_DAMAGE);
                } else {//如果僵尸血量小于子弹伤害，则僵尸血量清零
                    z->hp = 0;
                }
                // hp==0 击杀；hp>200 视为减法下溢后的脏值，同样清除
                if (z->hp == 0 || z->hp > 200u) {
                    Kill_Zombie(j);
                }
                g_game.dirty_rows |= (uint8_t)(1u << (b->lane + 1u));
                break;
            }
        }
    }
}

void Update_Waves(void)
{
    uint8_t alive_zombies = 0;
    uint8_t i;
    uint8_t spawn_lane;
    uint8_t spawn_type;
    uint8_t zombies_in_wave;//本波僵尸数量
    
    for (i = 0; i < MAX_ZOMBIES; i++) {
        if (g_game.zombies[i].type != ZOMBIE_NONE) {
            alive_zombies++;
        }
    }
    
    if (g_game.zombies_to_spawn > 0) {
        g_game.spawn_timer++;
        if (g_game.spawn_timer >= SPAWN_INTERVAL_TICKS) {//如果生成计时器大于生成间隔，则生成僵尸
            // 场上达上限：不扣减待生成计数，计时器卡在阈值
            if (alive_zombies >= MAX_ZOMBIES_ON_FIELD) {
                g_game.spawn_timer = SPAWN_INTERVAL_TICKS;
            } else {
                g_game.spawn_timer = 0;
                spawn_lane = PickSpawnLane();//选择生成轨道
                spawn_type = PickSpawnType();//选择生成僵尸类型
                if (Spawn_Zombie(spawn_lane, spawn_type)) {
                    if (g_game.zombies_to_spawn > 0) {//如果待生成僵尸数量大于0，则待生成僵尸数量减1
                        g_game.zombies_to_spawn--;
                    }
                    g_game.spawns_this_wave++;//本波已生成数加1
                }
            }
        }
    }
    
    if (alive_zombies == 0 && g_game.zombies_to_spawn == 0) {
        g_game.wave_timer++;//波次计时器加1
        
        if (g_game.current_wave > 0 && g_game.wave_timer == 1) {
            g_game.dirty_rows |= 0x01;//状态栏脏位
        }
        
        if (g_game.wave_timer >= WAVE_INTERVAL_TICKS) {//如果波次计时器大于波次间隔，则生成下一波
            g_game.wave_timer = 0;//波次计时器清零
            g_game.current_wave++;
            
            if (g_game.current_wave > g_game.total_waves) {//如果当前波次大于总波次，则游戏结束
                g_game.game_over_reason = 2;//游戏结束原因设置为2
                return;
            }
            
            zombies_in_wave = Wave_ZombieCount(g_game.current_wave);//获取本波僵尸数量
            g_game.zombies_to_spawn = zombies_in_wave;//待生成僵尸数量设置为本波僵尸数量
            g_game.spawn_timer = 0;//生成计时器清零
            g_game.spawns_this_wave = 0;//本波已生成数清零
            g_game.dirty_rows |= 0x01;//状态栏脏位
        }
    }
}

// ---- 输入 ----
//4x4 矩阵键盘返回的键值（1~16，0 表示没按）;独立按键返回的键值（0/1/2）
void Game_HandleInput(uint8_t matrix_key, uint8_t indie_key)
{
    switch (g_game.state) {//根据当前状态调用对应处理函数
        case STATE_START:      Game_HandleStartInput(matrix_key, indie_key);      break;
        case STATE_MENU:       Game_HandleMenuInput(matrix_key, indie_key);       break;
        case STATE_DIFFICULTY: Game_HandleDifficultyInput(matrix_key, indie_key); break;
        case STATE_PLAYING:    Game_HandlePlayingInput(matrix_key, indie_key);    break;
        case STATE_PAUSED:     Game_HandlePausedInput(matrix_key, indie_key);     break;
        case STATE_GAMEOVER:   Game_HandleGameOverInput(matrix_key, indie_key);   break;
        case STATE_HIGHSCORE:  Game_HandleHighScoreInput(matrix_key, indie_key);  break;
        default:
            break;
    }
}

void Game_HandleStartInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (matrix_key == MK_LEFT || matrix_key == MK_UP) {
        if (g_game.menu_page > 0u) {
            g_game.menu_page--;
            Render_StartPage(g_game.menu_page);
        }
    } else if (matrix_key == MK_RIGHT || matrix_key == MK_DOWN) {
        if (g_game.menu_page < 2u) {
            g_game.menu_page++;
            Render_StartPage(g_game.menu_page);
        }
    } else if (indie_key == KEY_CONFIRM) {
        g_game.state = STATE_DIFFICULTY;
        Render_Difficulty();
    } else if (matrix_key == MK_SCORE) {
        g_game.state = STATE_HIGHSCORE;
        Render_HighScore();
    }
}

void Game_HandleMenuInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (indie_key == KEY_CONFIRM) {//如果按下确认键，则进入难度选择页面
        g_game.state = STATE_DIFFICULTY;
        Render_Difficulty();
    } else if (matrix_key == MK_SCORE) {//如果按下分数键，则进入高分页面
        g_game.state = STATE_HIGHSCORE;
        Render_HighScore();
    }
}

void Game_HandleDifficultyInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (matrix_key == MK_SELECT_NUT) {//如果按下坚果键（13），则开始游戏，难度为简单
        Game_Start(DIFF_EASY);
    } else if (matrix_key == MK_SELECT_SHOOTER) {//如果按下射手键（14），则开始游戏，难度为普通
        Game_Start(DIFF_NORMAL);
    } else if (matrix_key == MK_SELECT_BANK) {//如果按下金库键（15），则开始游戏，难度为困难
        Game_Start(DIFF_HARD);
    } else if (indie_key == KEY_CANCEL || matrix_key == MK_EXIT) {//如果按下取消键或退出键，则返回主菜单
        g_game.state = STATE_START;
        g_game.menu_page = 0;
        Render_StartPage(0);
    }
}

void Game_HandlePlayingInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (matrix_key == MK_UP) {//如果按下上移键，则光标上移
        if (g_game.cursor_lane > 0) {//如果光标轨道大于0，则光标轨道减1
            g_game.cursor_lane--;
        }
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));//移动后轨道脏位
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 2u));//移动前轨道脏位
    } else if (matrix_key == MK_DOWN) {
        if (g_game.cursor_lane < GAME_LANES - 1u) {//如果光标轨道（0~2）小于最大轨道数（3）-1，则光标轨道加1
            g_game.cursor_lane++;
        }
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));//移动后轨道脏位
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane));//移动前轨道脏位 
    } else if (matrix_key == MK_LEFT) {//如果按下左移键，则光标左移
        if (g_game.cursor_col > 0) {//如果光标列大于0，则光标列减1
            g_game.cursor_col--;
        }
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (matrix_key == MK_RIGHT) {//如果按下右移键，则光标右移
        if (g_game.cursor_col < GAME_COLS - 1u) {//如果光标列（0~7）小于最大列数（8）-1，则光标列加1
            g_game.cursor_col++;
        }
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (matrix_key == MK_SELECT_NUT) {//如果按下坚果键（13），则选择坚果植物
        g_game.selected_plant = PLANT_NUT;
        g_game.dirty_rows |= 0x01;
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (matrix_key == MK_SELECT_SHOOTER) {//如果按下射手键（14），则选择射手植物
        g_game.selected_plant = PLANT_SHOOTER;
        g_game.dirty_rows |= 0x01;
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (matrix_key == MK_SELECT_BANK) {//如果按下金库键（15），则选择金库植物
        g_game.selected_plant = PLANT_BANK;
        g_game.dirty_rows |= 0x01;
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (matrix_key == MK_DESELECT) {//如果按下取消选择键（4），则取消选择植物
        g_game.selected_plant = PLANT_NONE;
        g_game.dirty_rows |= 0x01;
        g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
    } else if (indie_key == KEY_CONFIRM) {//如果按下确认键，则放置植物，如果未选择植物，则不放置
        if (g_game.selected_plant != PLANT_NONE) {//如果选择了植物，则放置植物
            Place_Plant(g_game.cursor_lane, g_game.cursor_col, g_game.selected_plant);
        }
    } else if (indie_key == KEY_CANCEL || matrix_key == MK_REMOVE) {//如果按下取消键或移除键
        if (g_game.selected_plant != PLANT_NONE) {//如果选择了植物，则取消选择植物
            g_game.selected_plant = PLANT_NONE;
            g_game.dirty_rows |= 0x01;
            g_game.dirty_rows |= (uint8_t)(1u << (g_game.cursor_lane + 1u));
        } else {
            Remove_Plant(g_game.cursor_lane, g_game.cursor_col);//如果未选择植物，则移除植物
        }
    } else if (matrix_key == MK_PAUSE) {//如果按下暂停键，则暂停游戏
        g_game.state = STATE_PAUSED;
        Render_Paused();
    }
}

void Game_HandlePausedInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (matrix_key == MK_CONTINUE || indie_key == KEY_CONFIRM) {//如果按下继续键或确认键，则继续游戏
        g_game.state = STATE_PLAYING;
        g_game.dirty_rows = 0x0F;
        Render_Playing();
    } else if (indie_key == KEY_CANCEL || matrix_key == MK_EXIT) {//如果按下取消键或退出键，则返回主菜单
        g_game.state = STATE_START;
        g_game.menu_page = 0;
        Render_StartPage(0);
    }
}

void Game_HandleGameOverInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (indie_key == KEY_CONFIRM) {//如果按下确认键，则重新开始游戏
        Game_Reset();
    } else if (indie_key == KEY_CANCEL || matrix_key == MK_EXIT) {//如果按下取消键或退出键，则返回主菜单
        g_game.state = STATE_START;
        g_game.menu_page = 0;
        Render_StartPage(0);
    }
}

void Game_HandleHighScoreInput(uint8_t matrix_key, uint8_t indie_key)
{
    if (matrix_key == MK_REMOVE) {//如果按下移除键，则清空高分
        memset(g_high_scores, 0, sizeof(g_high_scores));
        Save_HighScores();  // EEPROM 开启时写入全零分
        Buzzer_Request(80u);
        Buzzer_WaitDone();//等待蜂鸣器播放完成，防止蜂鸣器与LCD12864冲突
        Render_HighScore();//渲染高分界面
        return;
    }
    if (indie_key == KEY_CANCEL || indie_key == KEY_CONFIRM || matrix_key == MK_EXIT) {//如果按下取消键或确认键或退出键，则返回主菜单
        g_game.state = STATE_START;
        g_game.menu_page = 0;
        Render_StartPage(0);
    }
}

// ---- 显示 ----

void Render_StartPage(uint8_t page)
{
    lcd12864_clear();
    switch (page) {
        case 0:
            lcd12864_show_string(1, 0, "塔防游戏");
            lcd12864_show_string(0, 1, "OK=Start");
            lcd12864_show_string(0, 2, "8=排行榜");
            lcd12864_show_string(0, 3, "7=帮助");
            break;
        case 1:
            lcd12864_show_string(0, 0, "怎么玩");
            lcd12864_show_string(0, 1, "      2 up");
            lcd12864_show_string(0, 2, "5 left   7 right");
            lcd12864_show_string(0, 3, "      10 down");
            break;
        default:
            lcd12864_show_string(0, 0, "按键说明");
            lcd12864_show_string(0, 1, "13/14/15 Plant");
            lcd12864_show_string(0, 2, "OK Put;6 Del;3 P");
            lcd12864_show_string(0, 3, "1 Cont.;16 Quit");
            break;
    }
}

void Render_Difficulty(void)
{
    lcd12864_clear();
    lcd12864_show_string(1, 0, "难度选择");
    lcd12864_show_string(0, 1, "13:Easy  16=Back");
    lcd12864_show_string(0, 2, "14:Normal");
    lcd12864_show_string(0, 3, "15:Hard");
}

void Render_Playing(void)
{
    Render_StatusBar();
    Render_Lane(0);
    Render_Lane(1);
    Render_Lane(2);
}

void Render_Paused(void)
{
    lcd12864_clear();
    lcd12864_show_string(2, 0, "暂停");
    lcd12864_show_string(0, 1, "1=Continue");
    lcd12864_show_string(0, 2, "");
    lcd12864_show_string(0, 3, "16=Quit");
}

void Render_GameOver(void)
{
    lcd12864_clear();
    if (g_game.game_over_reason == 2) {
        lcd12864_show_string(2, 0, "VICTORY!");
    } else {
        lcd12864_show_string(2, 0, "GAME OVER");
    }
    
    Format_U16_3Digits(s_buf, g_game.score);
    lcd12864_show_string(0, 1, "得分:");
    lcd12864_show_string(5, 1, s_buf);
    
    Format_U16_3Digits(s_buf, g_game.game_seconds);
    lcd12864_show_string(0, 2, "时间:");
    lcd12864_show_string(5, 2, s_buf);
    
    lcd12864_show_string(0, 3, "OK=Retry 16=Menu");
}

void Render_HighScore(void)
{
    lcd12864_clear();
    lcd12864_show_string(2, 0, "排行榜");
    
    Format_U16_3Digits(s_buf, g_high_scores[DIFF_EASY]);
    lcd12864_show_string(0, 1, "E:");
    lcd12864_show_string(1, 1, s_buf);
    
    Format_U16_3Digits(s_buf, g_high_scores[DIFF_NORMAL]);
    lcd12864_show_string(4, 1, "N:");
    lcd12864_show_string(5, 1, s_buf);
    
    Format_U16_3Digits(s_buf, g_high_scores[DIFF_HARD]);
    lcd12864_show_string(0, 2, "H:");
    lcd12864_show_string(1, 2, s_buf);
    
    lcd12864_show_string(0, 3, "16=Back 6=Clear");
}
//渲染状态栏
void Render_StatusBar(void)
{
    memset(s_buf, ' ', 16u);
    s_buf[16] = '\0';
    
    s_buf[0] = 'G';//金币
    s_buf[1] = ':';
    s_buf[2] = (uint8_t)('0' + (g_game.gold / 100u) % 10u);
    s_buf[3] = (uint8_t)('0' + (g_game.gold / 10u) % 10u);
    s_buf[4] = (uint8_t)('0' + g_game.gold % 10u);
    
    s_buf[6] = 'W';//波次
    s_buf[7] = ':';
    s_buf[8] = (uint8_t)('0' + (g_game.current_wave / 10u) % 10u);
    s_buf[9] = (uint8_t)('0' + g_game.current_wave % 10u);
    
    s_buf[11] = 'S';//得分
    s_buf[12] = ':';
    s_buf[13] = (uint8_t)('0' + (g_game.score / 100u) % 10u);
    s_buf[14] = (uint8_t)('0' + (g_game.score / 10u) % 10u);
    s_buf[15] = (uint8_t)('0' + g_game.score % 10u);
    
    lcd12864_show_string(0, 0, s_buf);
}
//只对单轨写入，不写状态栏；将实体、植物、光标等字符缓存到lane_buf中
//lane_buf: 缓存行
//lane: 轨道
void Build_LaneString(uint8_t lane, uint8_t *lane_buf)
{
    uint8_t i, plant_col, display_pos;//植物列、显示列
    uint8_t plant_idx;//植物索引
    Plant *p;
    uint8_t cur_pos;//光标位置
    uint8_t under_ch;//光标下字符
    uint8_t blink;//光标闪烁
    
    memset(lane_buf, ' ', 16u);
    memset(entity_map, 0, 16u);
    lane_buf[16] = '\0';
    
    //僵尸层写入
    for (i = 0; i < MAX_ZOMBIES; i++) {
        if (g_game.zombies[i].type != ZOMBIE_NONE &&
            g_game.zombies[i].lane == lane &&
            g_game.zombies[i].display_pos < 16) {
            entity_map[g_game.zombies[i].display_pos] = g_game.zombies[i].type;
        }
    }
    
    //子弹层写入
    for (i = 0; i < MAX_BULLETS; i++) {
        if (g_game.bullets[i].active &&
            g_game.bullets[i].lane == lane &&
            g_game.bullets[i].display_pos < 16) {
            if (entity_map[g_game.bullets[i].display_pos] != 0) {
                if (entity_map[g_game.bullets[i].display_pos] == 3u) {
                    // 第二颗子弹同格：保持 3，勿变 4（否则会显示成 Z）
                } else if (entity_map[g_game.bullets[i].display_pos] == ZOMBIE_FAST ||
                    entity_map[g_game.bullets[i].display_pos] == 5u) {
                    entity_map[g_game.bullets[i].display_pos] = 5u;
                } else {
                    entity_map[g_game.bullets[i].display_pos] = 4u;
                }
            } else {
                entity_map[g_game.bullets[i].display_pos] = 3;
            }
        }
    }
    
    //植物层两字符写入
    for (plant_col = 0; plant_col < GAME_COLS; plant_col++) {
        display_pos = (uint8_t)(plant_col * 2u);//把植物列坐标 对齐到显示列坐标
        plant_idx = g_game.grid[lane][plant_col];
        
        if (plant_idx != 0) {//植物存在
            p = &g_game.plants[plant_idx - 1];
            switch (p->type) {//根据植物类型写入植物字符
                case PLANT_NUT:     lane_buf[display_pos] = 'N'; break;
                case PLANT_SHOOTER: lane_buf[display_pos] = 'S'; break;
                case PLANT_BANK:    lane_buf[display_pos] = 'B'; break;
                default: break;
            }
            //缓存植物血量
            if (p->hp >= 10) {
                lane_buf[display_pos + 1u] = '+';
            } else if (p->hp >= 5) {
                lane_buf[display_pos + 1u] = '-';
            } else {
                lane_buf[display_pos + 1u] = '.';
            }
        }
    }
    
    //实体层写入
    for (i = 0; i < 16; i++) {
        switch (entity_map[i]) {
            case 1: lane_buf[i] = 'Z'; break;
            case 2: lane_buf[i] = 'F'; break;
            case 3: lane_buf[i] = '-'; break;
            case 4: lane_buf[i] = 'Z'; break;
            case 5: lane_buf[i] = 'F'; break;
            default: break;
        }
    }
    
    //光标层写入
    cur_pos = (uint8_t)(g_game.cursor_col * 2u);
    if (g_game.cursor_lane == lane && cur_pos < 16) {
        under_ch = lane_buf[cur_pos];//下字符
        blink = (uint8_t)((g_game.game_ticks / 4u) % 2u);//闪烁，每4tick翻转一次（完整周期8tick），在0和1之间切换
        if (under_ch == ' ') {//如果下字符为空，则缓存_
            lane_buf[cur_pos] = '_';
        } else {//如果下字符不为空，则根据闪烁状态缓存*或下字符
            lane_buf[cur_pos] = blink ? (uint8_t)'*' : under_ch;
        }
        
        if (g_game.selected_plant != PLANT_NONE) {//如果选择了植物
            if (lane_buf[cur_pos + 1u] == ' ') {//如果下字符前一字符为空，则缓存小写植物字符
                switch (g_game.selected_plant) {
                    case PLANT_NUT:     lane_buf[cur_pos + 1u] = 'n'; break;
                    case PLANT_SHOOTER: lane_buf[cur_pos + 1u] = 's'; break;
                    case PLANT_BANK:    lane_buf[cur_pos + 1u] = 'b'; break;
                    default: break;
                }
            } else if (blink) {//如果闪烁，则缓存小写植物字符
                switch (g_game.selected_plant) {
                    case PLANT_NUT:     lane_buf[cur_pos + 1u] = 'n'; break;
                    case PLANT_SHOOTER: lane_buf[cur_pos + 1u] = 's'; break;
                    case PLANT_BANK:    lane_buf[cur_pos + 1u] = 'b'; break;
                    default: break;
                }
            }
        }
    }
}

void Render_Lane(uint8_t lane)//渲染指定轨道行
{
    Build_LaneString(lane, s_buf);//将实体、植物、光标等字符缓存到s_buf中
    lcd12864_show_string(0, (uint8_t)(lane + 1u), s_buf);//将s_buf中的字符显示到LCD12864的指定行；第0行是状态栏，所以从第1行开始
}

// ---- 高分 ----

// 读 EEPROM：按字节流回填三档分数（地址布局保持兼容）
void Load_HighScores(void)
{
#if USE_24C02_EEPROM
    uint8_t *p = (uint8_t *)g_high_scores;//分数指针
    uint8_t i;
    for (i = 0; i < sizeof(g_high_scores); i++) {//按字节流回填三档分数
        p[i] = AT24C02_ReadByte((unsigned char)(EE_SCORE_BASE + i));
    }
#else
    memset(g_high_scores, 0, sizeof(g_high_scores));//EEPROM 未开启时清空分数
#endif
}

// 写入三档分数字节流：地址布局保持兼容；每字节后 Delay(5) 等待 AT24C02 内部写完成
void Save_HighScores(void)
{
#if USE_24C02_EEPROM
    uint8_t *p = (uint8_t *)g_high_scores;//分数指针
    uint8_t i;
    for (i = 0; i < sizeof(g_high_scores); i++) {
        AT24C02_WriteByte((unsigned char)(EE_SCORE_BASE + i), p[i]);//按字节流写入三档分数
        Delay(5);
    }
#endif
}

//判断本局是否破纪录并保存
uint8_t Check_And_SaveScore(void)
{
    if (g_game.score > g_high_scores[g_game.difficulty]) {//如果本局得分高于当前难度历史分
        g_high_scores[g_game.difficulty] = g_game.score;
        Save_HighScores();//保存分数
        Buzzer_Request(120u);//播放破纪录音效
        return 1u;//返回1表示破纪录
    }
    return 0u;//返回0表示未破纪录
}
