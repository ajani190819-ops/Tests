#ifndef PRISM_ALIVE_SETTINGS_H
#define PRISM_ALIVE_SETTINGS_H
/* Global opt-in inputs, deliberately excluded from named colour presets. */
typedef struct {
    int computer, playback, microphone, camera, automatic, cameraMirror;
    int floor, ceiling, dark, bright;
} SensorCfg;

static SensorCfg DefaultSensorCfg(void) {
    SensorCfg s = {1, 0, 0, 0, 0, 1, 30, 100, 100, 800};
    return s;
}

static void NormalizeSensorCfg(SensorCfg *s) {
    if (s->floor < 0 || s->floor > 100) s->floor = 30;
    if (s->ceiling < 0 || s->ceiling > 100) s->ceiling = 100;
    if (s->floor > s->ceiling) s->floor = s->ceiling;
    if (s->dark < 0 || s->dark > 1000) s->dark = 100;
    if (s->bright < 0 || s->bright > 1000) s->bright = 800;
    /* A bad calibration is retained as unknown; the engine falls back to
       manual output instead of interpreting it as a dark room. */
}
#endif
