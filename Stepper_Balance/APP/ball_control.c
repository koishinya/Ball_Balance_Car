/**
 * ============================================================
 *  ball_control.c - 摆球位置控制 (外环) 实现
 *
 *  来帧即算: 每收到一帧球坐标, 用真实时间间隔估速并更新PD,
 *  适配 K230 约20Hz的抖动帧率 (速度做一阶低通滤波)
 *  串级: 计算后调用 CL_SetTargetAngle(θ_cmd) 交给内环执行
 * ============================================================
 */

#include "ball_control.h"
#include "APP/app_closed_loop.h"
#include "APP/app_cmd.h"   /* Sys_GetTickMs */

/* ============================================================
 *  状态
 * ============================================================ */
typedef struct {
    float kp, kd;
    float x_target;
    float x;          /* 当前球位 (K230/B命令喂入) */
    float x_prev;     /* 上一次球位 */
    float vel;        /* 估算球速 (低通) */
    float theta_cmd;  /* 摆杆目标角 */
    float theta_max;  /* 角限幅 */
    uint32_t last_ms; /* 上一帧时间戳 */
    bool  enabled;
    bool  first_frame;
} ball_ctrl_t;

static ball_ctrl_t g_ball;

/* ============================================================
 *  初始化
 * ============================================================ */
void BallCtrl_Init(void)
{
    g_ball.kp         = BALL_KP;
    g_ball.kd         = BALL_KD;
    g_ball.x_target   = 0.0f;
    g_ball.x          = 0.0f;
    g_ball.x_prev     = 0.0f;
    g_ball.vel        = 0.0f;
    g_ball.theta_cmd  = 0.0f;
    g_ball.theta_max  = BALL_THETA_MAX;
    g_ball.last_ms    = Sys_GetTickMs();
    g_ball.enabled    = false;
    g_ball.first_frame = true;
}

/* ============================================================
 *  设置目标 (启用外环)
 * ============================================================ */
void BallCtrl_SetTarget(float x_mm)
{
    g_ball.x_target = x_mm;
    g_ball.enabled  = true;
}

void BallCtrl_Disable(void)
{
    g_ball.enabled    = false;
    g_ball.theta_cmd  = 0.0f;
}

/* ============================================================
 *  喂入实测球位置 (来帧即算)
 * ============================================================ */
void BallCtrl_SetBallPos(float x_mm)
{
    uint32_t now   = Sys_GetTickMs();
    uint32_t dt_ms = now - g_ball.last_ms;
    g_ball.last_ms = now;

    /* 首帧: 只记录基准, 不算速度 (避免上电瞬间伪速度) */
    if (g_ball.first_frame)
    {
        g_ball.first_frame = false;
        g_ball.x_prev = x_mm;
        g_ball.x      = x_mm;
        g_ball.vel    = 0.0f;
        return;
    }

    /* 异常跳变过滤: 新值离上次接受值太远 → 视为丢失(data1=0)/噪声尖峰, 丢弃本帧 */
    float delta = x_mm - g_ball.x;
    if ((delta >  BALL_MAX_JUMP_MM) || (delta < -BALL_MAX_JUMP_MM))
    {
        return;   /* 保持上次有效位置/速度/命令 */
    }

    if (dt_ms == 0) dt_ms = 1;
    float dt_s    = (float)dt_ms / 1000.0f;
    float raw_vel = (x_mm - g_ball.x_prev) / dt_s;

    /* 一阶低通滤波 (新值权重 BALL_VEL_FILTER) */
    g_ball.vel = (1.0f - BALL_VEL_FILTER) * g_ball.vel
               + BALL_VEL_FILTER * raw_vel;

    g_ball.x_prev = x_mm;
    g_ball.x      = x_mm;

    if (!g_ball.enabled) return;

    /* PD → 摆杆角命令 */
    float err   = g_ball.x_target - g_ball.x;
    float theta = g_ball.kp * err - g_ball.kd * g_ball.vel;

    /* 角限幅 */
    if (theta >  g_ball.theta_max) theta =  g_ball.theta_max;
    if (theta < -g_ball.theta_max) theta = -g_ball.theta_max;

    g_ball.theta_cmd = theta;

    /* 串级: 送内环执行 */
    CL_SetTargetAngle(theta);
}

/* ============================================================
 *  查询
 * ============================================================ */
float BallCtrl_GetThetaCmd(void) { return g_ball.theta_cmd; }
float BallCtrl_GetBallPos(void)  { return g_ball.x; }
float BallCtrl_GetTarget(void)   { return g_ball.x_target; }
float BallCtrl_GetVel(void)      { return g_ball.vel; }
bool  BallCtrl_IsEnabled(void)   { return g_ball.enabled; }
