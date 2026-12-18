#ifndef REDAMP_AMBIENT_H
#define REDAMP_AMBIENT_H
#include <string.h>
#include <stdint.h>
/* IDs are the displayed alphabetical order. Earlier development IDs changed. */
enum {
    AMBIENT_DEEP_DRONE, AMBIENT_FOREST_STREAM, AMBIENT_GLASS_LAKE,
    AMBIENT_NIGHT_RAIN, AMBIENT_OCEAN_TIDES, AMBIENT_QUIET_SPACE,
    AMBIENT_SLOW_KEYS, AMBIENT_SOFT_BELLS, AMBIENT_TAPE_ECHO,
    AMBIENT_WARM_PADS, AMBIENT_PRESETS
};
static inline int ambient_valid_id(int id) { return id>=0 && id<AMBIENT_PRESETS; }
static inline int ambient_preset_id(int row) { return ambient_valid_id(row)?row:-1; }
static inline int ambient_id(const char *p) {
    if(!p || strncmp(p,"ambient:",8))return -1;
    const char *q=p+8;
    return q[0]>='0' && q[0]<='9' && !q[1] && ambient_valid_id(q[0]-'0') ? q[0]-'0' : -1;
}
static inline const char *ambient_name(int id) {
    static const char *const names[AMBIENT_PRESETS]={
        "Deep Drone","Forest Stream","Glass Lake","Night Rain","Ocean Tides",
        "Quiet Space","Slow Keys","Soft Bells","Tape Echo","Warm Pads"
    };
    return ambient_valid_id(id)?names[id]:"Ambient Radio";
}
typedef struct ambient_synth ambient_synth;
ambient_synth *ambient_open(int preset);
ambient_synth *ambient_open_seeded(int preset, uint32_t seed);
int ambient_read(ambient_synth *s,float *out,int frames);
void ambient_close(ambient_synth *s);
#endif
