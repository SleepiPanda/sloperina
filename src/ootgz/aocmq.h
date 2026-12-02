/* Master Quest mode toggle (1.1.1): AoC flag + IsLastSelectedMQMode + SeqOneShotSetMQMode. */
#ifndef AOCMQ_H
#define AOCMQ_H

#include <stdbool.h>

/* Persisted in settings.ini (force_aoc_mq). */
extern bool aocmq_enabled;

/* True on builds where the Master Quest offsets are known (1.1.1; absent on 1.0.0). */
bool aocmq_available(void);

/* Turn Master Quest mode on or off and apply or restore immediately. */
void aocmq_set(bool on);

/* Keep Master Quest mode applied while enabled, and restore when turned off. */
void aocmq_frame(void);

#endif
