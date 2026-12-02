/* Force SeqQueryHasAoCMQ (AoC Master Quest ownership flag, 1.1.1). */
#ifndef AOCMQ_H
#define AOCMQ_H

#include <stdbool.h>

/* Persisted in settings.ini (force_aoc_mq). */
extern bool aocmq_enabled;

/* True on builds where the AoC manager offsets are known (1.1.1; absent on 1.0.0). */
bool aocmq_available(void);

/* Turn the override on or off and apply or restore the flag immediately. */
void aocmq_set(bool on);

/* Keep the flag set while enabled, and capture/restore the game's original value. */
void aocmq_frame(void);

#endif
