
// 塔防游戏头文件
// 硬件：STC89C52RC + LCD12864（中文字库）+ 4x4 矩阵键盘 + 2 独立键

#ifndef __GAME_H__
#define __GAME_H__

#include "headfile.h"

// ---- 游戏常量 ----

// 网格：文本 4 行 x 16 列，其中 3 条为战场轨道
#define GAME_LANES          3       // 轨道数（LCD 行 1~3）
#define GAME_COLS           8       // 每轨列数（植物格）
#define GAME_DISPLAY_COLS   16      // LCD 每行字符数

// 对象池上限
#define MAX_PLANTS          15
#define MAX_ZOMBIES         8
#define MAX_BULLETS         6

// 场上僵尸同时存在上限（含移动中），不得大于 MAX_ZOMBIES
#define MAX_ZOMBIES_ON_FIELD    5

// 植物类型
#define PLANT_NONE          0
#define PLANT_NUT           1       // 坚果，阻挡
#define PLANT_SHOOTER       2       // 射手，发射子弹
#define PLANT_BANK          3       // 金库，产金

// 僵尸类型
#define ZOMBIE_NONE         0
#define ZOMBIE_NORMAL       1       // 普通
#define ZOMBIE_FAST         2       // 快速

// 游戏状态机
#define STATE_START         0
#define STATE_MENU          1
#define STATE_DIFFICULTY    2
#define STATE_PLAYING       3
#define STATE_PAUSED        4
#define STATE_GAMEOVER      5
#define STATE_HIGHSCORE     6

// 难度档位
#define DIFF_EASY           0
#define DIFF_NORMAL         1
#define DIFF_HARD           2

// 独立键键值
#define KEY_CONFIRM         1       // P3.1 确认
#define KEY_CANCEL          2       // P3.0 取消

// 矩阵键映射（MatrixKey 返回 1~16）
#define MK_UP               2       // 光标上移
#define MK_DOWN             10      // 光标下移
#define MK_LEFT             5       // 光标左移
#define MK_RIGHT            7       // 光标右移
#define MK_SELECT_NUT       13      // 选坚果
#define MK_SELECT_SHOOTER   14      // 选射手
#define MK_SELECT_BANK      15      // 选金库
#define MK_DESELECT         4       // 取消选择
#define MK_PAUSE            3       // 暂停
#define MK_CONTINUE         1       // 继续
#define MK_REMOVE           6       // 移除植物
#define MK_SCORE            8       // 查看高分
#define MK_EXIT             16      // 退出/回菜单

// 经济（与难度无关；难度只改总波次）
#define INITIAL_GOLD            200
#define COST_NUT                20
#define COST_SHOOTER            40
#define COST_BANK               80
#define BANK_INCOME             10       // 金库每次结算产出
#define KILL_REWARD_NORMAL      5
#define KILL_REWARD_FAST        10
#define GOLD_PER_TICK           2        // 自然涨金；Update_Economy 约每秒加一次

// 植物数值
#define HP_NUT                  30
#define HP_SHOOTER              10
#define HP_BANK                 15
#define SHOOTER_INTERVAL        10      // 射手射击间隔（100ms tick）
#define BANK_INTERVAL           15      // 金库产出间隔（100ms tick）
#define BULLET_DAMAGE           4

// 僵尸：tick 间隔越大移动越慢；HP 与子弹伤害配合关卡节奏
#define HP_ZOMBIE_NORMAL        28
#define HP_ZOMBIE_FAST          24
#define SPEED_ZOMBIE_NORMAL     10      // 普僵相邻格移动间隔（game tick）
#define SPEED_ZOMBIE_FAST       7       // 快僵间隔更短
#define DAMAGE_ZOMBIE_NORMAL    2
#define DAMAGE_ZOMBIE_FAST      1

// 波次：Easy/Normal/Hard 仅总波次不同；每波数量在 game.c 按公式递增
#define WAVE_COUNT_EASY         3
#define WAVE_COUNT_NORMAL       8
#define WAVE_COUNT_HARD         12
#define WAVE_INTERVAL_TICKS     100     // 波间间隔（100ms tick），约 10s
#define SPAWN_INTERVAL_TICKS    12      // 相邻生成间隔（100ms tick）

// 逻辑节拍周期（与 Timer0 一致）
#define GAME_TICK_MS            100

// ---- 数据结构 ----

// 植物（5 字节）
typedef struct {
    uint8_t type;        // PLANT_NONE / NUT / SHOOTER / BANK
    uint8_t lane;        // 轨 0~2
    uint8_t plant_col;   // 植物列 0~7
    uint8_t hp;
    uint8_t timer;       // 通用计时（100ms），植物自己的行为计时器
} Plant;

// 僵尸（5 字节）
typedef struct {
    uint8_t type;        // ZOMBIE_NONE / NORMAL / FAST
    uint8_t lane;
    uint8_t display_pos; // 显示列 0~15（15 最右，0 最左）
    uint8_t hp;
    uint8_t move_timer;  // 移动/攻击节拍
} Zombie;

// 子弹（3 字节）
typedef struct {
    uint8_t lane;
    uint8_t display_pos; // 显示列 0~15
    uint8_t active;      // 0/1
} Bullet;

// 全局游戏状态
typedef struct {
    // 流程
    uint8_t state;
    uint8_t menu_page;
    uint8_t difficulty;
    uint8_t current_wave;
    uint8_t total_waves;

    // 时间
    uint16_t game_ticks;     // 100ms 计数
    uint16_t game_seconds;

    // 分数经济
    uint16_t gold;
    uint16_t score;

    // 波次与生成
    uint16_t wave_timer;//波次计时器
    uint8_t  zombies_to_spawn;//待生成僵尸数量
    uint8_t  spawn_timer;//生成计时器
    uint8_t  spawns_this_wave;  // 本波已生成数，与快/普交替逻辑同步

    // 光标与预选
    uint8_t cursor_lane;
    uint8_t cursor_col;
    uint8_t selected_plant;

    // 实体池，每一个元素都是一个实体的状态结构体
    Plant plants[MAX_PLANTS];//植物池;对象池槽位是否在用、是什么植物；每次放置找最前面的空槽，移除后变空槽
    Zombie zombies[MAX_ZOMBIES];//僵尸池;
    Bullet bullets[MAX_BULLETS];//子弹池;

    // grid[lane][col] = 植物池下标+1，0 表示空
    uint8_t grid[GAME_LANES][GAME_COLS];//地图某格是否占用、占用的是对象池哪个槽位

    // 脏行：bit0 状态行，bit1~3 三道
    uint8_t dirty_rows;

    // 结束原因：0 未结束，1 失守，2 通关
    uint8_t game_over_reason;

} GameState;

// ---- 全局变量 ----

extern xdata GameState g_game;
extern volatile uint8_t g_tick_flag;     // 每 100ms 由定时器置位
extern xdata uint16_t g_high_scores[3];   // Easy / Normal / Hard

// ---- 函数声明 ----

void Game_Init(void);
void Game_Start(uint8_t difficulty);
void Game_Reset(void);

void Game_Update(void);

void Game_HandleInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandleStartInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandleMenuInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandleDifficultyInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandlePlayingInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandlePausedInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandleGameOverInput(uint8_t matrix_key, uint8_t indie_key);
void Game_HandleHighScoreInput(uint8_t matrix_key, uint8_t indie_key);

void Game_UpdatePlaying(void);
void Update_Plants(void);
void Update_Zombies(void);
void Update_Bullets(void);
void Update_Economy(void);
void Update_Waves(void);
void Check_Collisions(void);

uint8_t Place_Plant(uint8_t lane, uint8_t plant_col, uint8_t type);
void Remove_Plant(uint8_t lane, uint8_t plant_col);
Plant* Find_Plant(uint8_t lane, uint8_t plant_col);

uint8_t Spawn_Zombie(uint8_t lane, uint8_t type);
void Kill_Zombie(uint8_t index);

uint8_t Spawn_Bullet(uint8_t lane, uint8_t plant_col);

void Render_StartPage(uint8_t page);
void Render_Difficulty(void);
void Render_Playing(void);
void Render_Paused(void);
void Render_GameOver(void);
void Render_HighScore(void);
void Render_StatusBar(void);
void Render_Lane(uint8_t lane);
void Build_LaneString(uint8_t lane, uint8_t *buf);

void Load_HighScores(void);
void Save_HighScores(void);
uint8_t Check_And_SaveScore(void);  // 返回 1：破纪录并已写 RAM（及 EEPROM 若启用）

uint8_t Get_PlantCost(uint8_t type);
uint8_t Get_PlantHP(uint8_t type);
uint8_t Get_ZombieHP(uint8_t type);
uint8_t Get_ZombieSpeed(uint8_t type);
uint8_t Get_ZombieDamage(uint8_t type);

#include "buzzer.h"

#endif  // __GAME_H__
