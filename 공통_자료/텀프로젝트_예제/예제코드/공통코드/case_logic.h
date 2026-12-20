#ifndef CASE_LOGIC_H
#define CASE_LOGIC_H
#include <stdbool.h>
#include <stdint.h>
/* All times are unsigned milliseconds. Differences support uint32_t wrap. */
bool CaseFresh(uint32_t now, uint32_t measured_at, bool valid, uint32_t limit_ms);

typedef enum { VENT_OFF, VENT_ON, VENT_WINDOW_OPEN, VENT_SENSOR_FAULT } VentMode;
typedef struct { bool demand; VentMode mode; } VentState;
void VentStep(VentState *s, bool usable, int32_t temperature_centi_c, bool window_open);

typedef enum { GATE_NEAR, GATE_CLEAR_WAIT, GATE_CLOSED, GATE_SENSOR_FAULT } GateMode;
typedef struct { bool open, clear_pending; uint32_t clear_since; GateMode mode; } GateState;
void GateStep(GateState *s, uint32_t now, bool usable, uint32_t distance_mm);

typedef enum { POSTURE_LEVEL, POSTURE_PENDING, POSTURE_ALERT, POSTURE_MOVING,
               POSTURE_SENSOR_FAULT } PostureMode;
typedef struct { bool tilted; uint32_t tilted_since; PostureMode mode; } PostureState;
void PostureStep(PostureState *s, uint32_t now, bool usable, const int32_t accel_mg[3]);

typedef enum { ROTOR_STOPPED, ROTOR_RUNNING, ROTOR_FAULT } RotorMode;
typedef struct { RotorMode mode; uint32_t started_at, start_edges; } RotorState;
void RotorStep(RotorState *s, uint32_t now, bool button_pressed,
               uint32_t edge_count, uint32_t last_edge_at);
#endif
