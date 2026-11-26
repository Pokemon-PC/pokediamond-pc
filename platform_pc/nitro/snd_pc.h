/*
 * snd_pc.h - software DS sound driver (see snd_pc.c).
 */
#ifndef PDP_SND_PC_H
#define PDP_SND_PC_H

#include "SND_main.h"
#include "SND_work.h"
#include "SND_interface.h"
#include "SND_alarm.h"
#include "SND_bank.h"
#include "SND_command.h"
#include "SND_util.h"

/* Game-thread work once per V-Blank: alarm callbacks, and running the driver
 * when there is no audio device. */
void pc_snd_vblank(void);
/* Power-on state (soft reset). */
void pc_snd_reset(void);

#endif
