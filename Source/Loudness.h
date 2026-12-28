#pragma once
#include "ProSound.h"
// Loudness boost into the shared ProSound output stage (tone, width, punch, glue, lookahead limiter).
struct Loudness {
    prosound::Master master;
    void prepare(double sampleRate) { master.set.driveDb = 0.0f; master.set.threshDb = -6.0f; master.prepare(sampleRate); }
    static float gainFromDb(float db) { return std::pow(10.0f, db / 20.0f); }
    void process(float& l, float& r, float boost) { l *= boost; r *= boost; master.process(&l, &r, 1); }
    int latency() const { return master.latency(); }
};
