#include "case_logic.h"
bool CaseFresh(uint32_t now, uint32_t measured_at, bool valid, uint32_t limit_ms)
{
    return valid && (uint32_t)(now - measured_at) <= limit_ms;
}
void VentStep(VentState *s, bool usable, int32_t temperature_centi_c, bool window_open)
{
    if (!usable) { s->demand = false; s->mode = VENT_SENSOR_FAULT; return; }
    if (window_open) { s->demand = false; s->mode = VENT_WINDOW_OPEN; return; }
    if (temperature_centi_c >= 2600) s->demand = true;
    else if (temperature_centi_c <= 2400) s->demand = false;
    s->mode = s->demand ? VENT_ON : VENT_OFF;
}
void GateStep(GateState *s, uint32_t now, bool usable, uint32_t distance_mm)
{
    if (!usable) {
        s->open = true; s->clear_pending = false; s->mode = GATE_SENSOR_FAULT; return;
    }
    if (distance_mm <= 200U) {
        s->open = true; s->clear_pending = false; s->mode = GATE_NEAR; return;
    }
    if (distance_mm < 300U) {
        s->clear_pending = false;
        s->mode = s->open ? GATE_NEAR : GATE_CLOSED; return;
    }
    if (!s->open) { s->mode = GATE_CLOSED; return; }
    if (!s->clear_pending) { s->clear_pending = true; s->clear_since = now; }
    if ((uint32_t)(now - s->clear_since) >= 2000U) {
        s->open = false; s->clear_pending = false; s->mode = GATE_CLOSED;
    } else s->mode = GATE_CLEAR_WAIT;
}
void PostureStep(PostureState *s, uint32_t now, bool usable, const int32_t accel_mg[3])
{
    if (!usable) { s->tilted = false; s->mode = POSTURE_SENSOR_FAULT; return; }
    int64_t x = accel_mg[0], y = accel_mg[1], z = accel_mg[2];
    int64_t xy2 = x*x + y*y, z2 = z*z, magnitude2 = xy2 + z2;
    /* +/-2 g samples, gravitational direction valid near 1 g. */
    if (magnitude2 < 700LL*700 || magnitude2 > 1300LL*1300) {
        s->tilted = false; s->mode = POSTURE_MOVING; return;
    }
    /* Z-up reference. tan(30 deg)^2 = 1/3; tan(20 deg)^2 ~= 0.1325. */
    bool over_30 = z <= 0 || 3*xy2 > z2;
    bool below_20 = z > 0 && 10000*xy2 < 1325*z2;
    if (!s->tilted && over_30) { s->tilted = true; s->tilted_since = now; }
    else if (s->tilted && below_20) s->tilted = false;
    if (!s->tilted) s->mode = POSTURE_LEVEL;
    else s->mode = (uint32_t)(now - s->tilted_since) >= 3000U
                ? POSTURE_ALERT : POSTURE_PENDING;
}
void RotorStep(RotorState *s, uint32_t now, bool button_pressed,
               uint32_t edge_count, uint32_t last_edge_at)
{
    if (button_pressed) {
        if (s->mode == ROTOR_STOPPED) {
            s->mode = ROTOR_RUNNING; s->started_at = now; s->start_edges = edge_count;
        } else { s->mode = ROTOR_STOPPED; }
        return;
    }
    if (s->mode != ROTOR_RUNNING) return;
    if ((uint32_t)(now - s->started_at) < 1500U) return;
    if (edge_count == s->start_edges || (uint32_t)(now - last_edge_at) >= 700U)
        s->mode = ROTOR_FAULT;
}
