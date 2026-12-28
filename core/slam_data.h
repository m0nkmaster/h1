/* h1 - BONK SLAM's hits. Written by tools/samples/drums.py --slam: do not edit. */
#pragma once
#include "plunk_data.h"

enum {
    SL_KICK,       /* the bass drum */
    SL_STICK,      /* the sidestick */
    SL_SNARE,      /* the snare */
    SL_CLAP,       /* the hand clap */
    SL_TOM,        /* the tom: all three, as in the machine, are this one at another speed */
    SL_HAT,        /* the closed hi-hat */
    SL_CABASA,     /* the cabasa */
    SL_COWBELL,    /* the cowbell */
    SL_OPEN,       /* the open hi-hat */
    SL_CRASH,      /* the crash */
    SL_N
};

extern const PlunkZone slam_zones[SL_N];
extern const uint8_t slam_data[];
