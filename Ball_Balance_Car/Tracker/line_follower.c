#include "line_follower.h"

#include "../Motor/pid.h"

#define LINE_FOLLOWER_PERIOD_S              (0.020f)
#define LINE_FOLLOWER_KP                    (20.0f)
#define LINE_FOLLOWER_KI                    (0.0f)
#define LINE_FOLLOWER_KD                    (0.2f)
#define LINE_FOLLOWER_STEERING_LIMIT_MM_S   (150.0f)
#define LINE_FOLLOWER_TARGET_LIMIT_MM_S     (450.0f)
#define LINE_FOLLOWER_LOST_SPEED_MM_S       (100.0f)
#define LINE_FOLLOWER_MARKER_CONFIRM_COUNT  (3U)

static pid_ctrl_t s_line_pid;
static line_route_t s_route;
static line_follower_status_t s_status;
static uint32_t s_start_ms;
static uint32_t s_last_valid_line_ms;
static uint8_t s_marker_confirm_count;
static bool s_has_valid_line;
static bool s_marker_departed;

static float LineFollower_Clamp(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

static float LineFollower_Min(float left, float right)
{
    return (left < right) ? left : right;
}

static bool LineFollower_RouteIsValid(const line_route_t *route)
{
    if (route == 0) {
        return false;
    }
    if ((route->target_distance_mm <= 0.0f) ||
        (route->cruise_speed_mm_s <= 0.0f) ||
        (route->approach_speed_mm_s <= 0.0f) ||
        (route->approach_speed_mm_s > route->cruise_speed_mm_s) ||
        (route->cruise_speed_mm_s > LINE_FOLLOWER_TARGET_LIMIT_MM_S) ||
        (route->decel_distance_mm <= route->brake_lead_mm) ||
        (route->brake_lead_mm < 0.0f) ||
        (route->overrun_distance_mm < 0.0f) ||
        (route->line_loss_grace_ms == 0U)) {
        return false;
    }
    if ((route->finish_mode != LINE_FINISH_BY_DISTANCE) &&
        (route->finish_mode != LINE_FINISH_BY_MARKER)) {
        return false;
    }
    if ((route->finish_mode == LINE_FINISH_BY_MARKER) &&
        ((route->marker_arm_distance_mm < 0.0f) ||
         (route->marker_arm_distance_mm > route->target_distance_mm))) {
        return false;
    }
    return true;
}

static float LineFollower_CalculateBaseSpeed(float remaining_mm)
{
    float ramp;
    float span;

    if (remaining_mm >= s_route.decel_distance_mm) {
        return s_route.cruise_speed_mm_s;
    }
    if (remaining_mm <= s_route.brake_lead_mm) {
        return s_route.approach_speed_mm_s;
    }

    span = s_route.decel_distance_mm - s_route.brake_lead_mm;
    ramp = (remaining_mm - s_route.brake_lead_mm) / span;
    return s_route.approach_speed_mm_s +
           (s_route.cruise_speed_mm_s - s_route.approach_speed_mm_s) * ramp;
}

static void LineFollower_ClearCommand(line_follower_command_t *command)
{
    command->left_target_mm_s = 0.0f;
    command->right_target_mm_s = 0.0f;
    s_status.left_target_mm_s = 0.0f;
    s_status.right_target_mm_s = 0.0f;
    s_status.base_speed_mm_s = 0.0f;
}

static void LineFollower_SetTerminalState(line_follower_state_t state,
                                          line_follower_command_t *command)
{
    s_status.state = state;
    LineFollower_ClearCommand(command);
}

static bool LineFollower_UpdateMarker(const line_follower_input_t *input)
{
    if (!input->finish_marker_detected) {
        s_marker_departed = true;
        s_marker_confirm_count = 0U;
    }

    s_status.finish_marker_armed =
        s_marker_departed &&
        (input->distance_mm >= s_route.marker_arm_distance_mm);

    if (!s_status.finish_marker_armed || !input->finish_marker_detected) {
        return false;
    }

    if (s_marker_confirm_count < LINE_FOLLOWER_MARKER_CONFIRM_COUNT) {
        s_marker_confirm_count++;
    }
    return (s_marker_confirm_count >= LINE_FOLLOWER_MARKER_CONFIRM_COUNT);
}

void LineFollower_Init(void)
{
    PID_Init(&s_line_pid,
             LINE_FOLLOWER_KP,
             LINE_FOLLOWER_KI,
             LINE_FOLLOWER_KD,
             0.0f,
             LINE_FOLLOWER_STEERING_LIMIT_MM_S);
    LineFollower_Reset();
}

bool LineFollower_Start(const line_route_t *route, uint32_t now_ms)
{
    if (!LineFollower_RouteIsValid(route)) {
        return false;
    }

    s_route = *route;
    PID_Reset(&s_line_pid);

    s_status.state = LINE_FOLLOWER_RUNNING;
    s_status.deviation = 0;
    s_status.base_speed_mm_s = 0.0f;
    s_status.steering_mm_s = 0.0f;
    s_status.left_target_mm_s = 0.0f;
    s_status.right_target_mm_s = 0.0f;
    s_status.distance_mm = 0.0f;
    s_status.remaining_mm = route->target_distance_mm;
    s_status.elapsed_ms = 0U;
    s_status.line_loss_ms = 0U;
    s_status.finish_marker_armed = false;

    s_start_ms = now_ms;
    s_last_valid_line_ms = now_ms;
    s_marker_confirm_count = 0U;
    s_has_valid_line = false;
    s_marker_departed = false;
    return true;
}

line_follower_state_t LineFollower_Update20ms(
    const line_follower_input_t *input,
    line_follower_command_t *command)
{
    float base_speed;
    float steering;
    float steering_limit;

    if ((input == 0) || (command == 0)) {
        if (command != 0) {
            LineFollower_ClearCommand(command);
        }
        s_status.state = LINE_FOLLOWER_FAULT_ROUTE;
        return s_status.state;
    }

    if (s_status.state != LINE_FOLLOWER_RUNNING) {
        LineFollower_ClearCommand(command);
        return s_status.state;
    }

    s_status.deviation = input->deviation;
    s_status.distance_mm = input->distance_mm;
    s_status.remaining_mm = s_route.target_distance_mm - input->distance_mm;
    s_status.elapsed_ms = input->now_ms - s_start_ms;

    if ((s_route.route_timeout_ms != 0U) &&
        (s_status.elapsed_ms >= s_route.route_timeout_ms)) {
        LineFollower_SetTerminalState(LINE_FOLLOWER_FAULT_ROUTE, command);
        return s_status.state;
    }

    if (s_route.finish_mode == LINE_FINISH_BY_DISTANCE) {
        if (s_status.remaining_mm <= s_route.brake_lead_mm) {
            LineFollower_SetTerminalState(LINE_FOLLOWER_ARRIVED, command);
            return s_status.state;
        }
    } else {
        if (LineFollower_UpdateMarker(input)) {
            LineFollower_SetTerminalState(LINE_FOLLOWER_ARRIVED, command);
            return s_status.state;
        }
        if (input->distance_mm >=
            (s_route.target_distance_mm + s_route.overrun_distance_mm)) {
            LineFollower_SetTerminalState(LINE_FOLLOWER_FAULT_ROUTE, command);
            return s_status.state;
        }
    }

    base_speed = LineFollower_CalculateBaseSpeed(s_status.remaining_mm);

    if (input->line_valid) {
        steering = PID_Compute(&s_line_pid,
                               0.0f,
                               (float)input->deviation,
                               LINE_FOLLOWER_PERIOD_S);
        s_status.steering_mm_s = steering;
        s_status.line_loss_ms = 0U;
        s_last_valid_line_ms = input->now_ms;
        s_has_valid_line = true;
    } else {
        if (!s_has_valid_line) {
            LineFollower_SetTerminalState(LINE_FOLLOWER_FAULT_LINE, command);
            return s_status.state;
        }

        s_status.line_loss_ms = input->now_ms - s_last_valid_line_ms;
        if (s_status.line_loss_ms >= s_route.line_loss_grace_ms) {
            LineFollower_SetTerminalState(LINE_FOLLOWER_FAULT_LINE, command);
            return s_status.state;
        }

        base_speed = LineFollower_Min(base_speed,
                                      LINE_FOLLOWER_LOST_SPEED_MM_S);
        steering = s_status.steering_mm_s;
    }

    steering_limit = LineFollower_Min(LINE_FOLLOWER_STEERING_LIMIT_MM_S,
                                      base_speed);
    steering = LineFollower_Clamp(steering,
                                  -steering_limit,
                                  steering_limit);

    command->left_target_mm_s = LineFollower_Clamp(
        base_speed - steering, 0.0f, LINE_FOLLOWER_TARGET_LIMIT_MM_S);
    command->right_target_mm_s = LineFollower_Clamp(
        base_speed + steering, 0.0f, LINE_FOLLOWER_TARGET_LIMIT_MM_S);

    s_status.base_speed_mm_s = base_speed;
    s_status.steering_mm_s = steering;
    s_status.left_target_mm_s = command->left_target_mm_s;
    s_status.right_target_mm_s = command->right_target_mm_s;
    return s_status.state;
}

void LineFollower_Reset(void)
{
    PID_Reset(&s_line_pid);

    s_status.state = LINE_FOLLOWER_IDLE;
    s_status.deviation = 0;
    s_status.base_speed_mm_s = 0.0f;
    s_status.steering_mm_s = 0.0f;
    s_status.left_target_mm_s = 0.0f;
    s_status.right_target_mm_s = 0.0f;
    s_status.distance_mm = 0.0f;
    s_status.remaining_mm = 0.0f;
    s_status.elapsed_ms = 0U;
    s_status.line_loss_ms = 0U;
    s_status.finish_marker_armed = false;

    s_start_ms = 0U;
    s_last_valid_line_ms = 0U;
    s_marker_confirm_count = 0U;
    s_has_valid_line = false;
    s_marker_departed = false;
}

void LineFollower_GetStatus(line_follower_status_t *status)
{
    if (status != 0) {
        *status = s_status;
    }
}
