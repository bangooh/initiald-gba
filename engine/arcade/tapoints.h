#ifndef TOUR_ARCADE_TAPOINTS_H
#define TOUR_ARCADE_TAPOINTS_H

/* Native/src/original_time_attack_points.cpp (07DE00..07DF32) and
 * main.cpp's pre-insertion record snapshot. Supply all times in a single
 * unit, e.g. GBA frames. A zero previous time denotes an empty record.
 * Only settle a full Time Attack once, before writing the PB and ranking.
 * finished is true at the goal, false on time up. Quitting earns nothing
 * and must skip this call. The caller caps the balance at 999999999. */
static inline unsigned taPoints(int finished, unsigned elapsed,
                                unsigned priorCourse, unsigned priorModel,
                                unsigned priorPersonal) {
    unsigned points = 1000u;
    if (!finished) return points;
    points += 2000u;
    if (!priorCourse || elapsed < priorCourse) points += 1000u;
    if (!priorModel || elapsed < priorModel) points += 500u;
    if (!priorPersonal || elapsed < priorPersonal) points += 500u;
    return points;
}

#endif
