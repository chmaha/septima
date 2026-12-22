#include "M7Laws.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reverb
{
namespace
{
double shelfDb (double hz, double corner, double db)
{
    return db / (1 + std::pow (hz / corner, 4));
}

double vlfDb (double hz, double corner, double slope, double base, double cut)
{
    return shelfDb (hz, corner, base + slope * cut);
}
}

double decaySeconds (const Controls& c, const LateLaws& w, double hz)
{
    const double low = 1 / (1 + std::pow (hz / (w.lf_ratio * c.lfCrossoverHz), w.lf_order));
    const double lowPower = w.lf_power + w.lf_short * std::exp (-c.reverbTime / 0.5) + (c.lfMultiply < 1 ? w.lf_less : 0);
    const double loop = 6 * w.loop * std::pow (c.reverbTime, w.loop_rt);
    const double extra = std::pow (c.hfMultiply, -w.hf_power) - 1;
    const double atCrossover = std::min (30.0, loop * extra / (1 + w.hf_sat * std::max (0.0, extra)) / c.reverbTime);
    const double high = std::log10 (1 + std::pow (hz / (w.hf_ratio * c.hfCrossoverHz), 2) * (std::pow (10.0, atCrossover) - 1)) / loop;
    const double loss = (1 + (std::pow (c.lfMultiply, -lowPower) - 1) * low) / c.reverbTime + high + w.air * std::pow (hz / 1e4, w.air_order);
    const double seconds = std::exp (w.scale) / std::max (loss, 1e-3);
    const double floor = std::min (w.floor, c.reverbTime) / std::sqrt (1 + std::pow (1000 * w.floor_ratio / hz, 4));
    return std::clamp (seconds * std::pow (1 + std::pow (floor / seconds, w.floor_sharp), 1 / w.floor_sharp), 0.05, 60.0);
}

EngineSettings engineSettings (const Controls& c, const Laws& laws)
{
    const auto& w = laws.late[c.algorithm == Algorithm::v2 ? 1 : 0];
    const auto& e = laws.early;
    const double rt = std::clamp (c.reverbTime, 0.1, 30.0), lnRt = std::log (rt);
    const double size = c.size / 30, density = c.density / 10, diffusion = c.diffusion / 10;

    EngineSettings s;
    auto& l = s.late;
    for (std::size_t k = 0; k < kOctaves; ++k) l.decaySeconds[k] = decaySeconds (c, w, kOctaveHz[k]);

    const double bounded = std::clamp (lnRt, std::log (0.3), std::log (6.0));
    const double onset = std::exp (w.onset + w.onset_rt * bounded + w.onset_size * size + w.onset_dens * density + w.onset_diff * diffusion);
    for (std::size_t side = 0; side < 2; ++side)
        l.onsetMs[side] = { 3.1, 7.3, onset * w.stage_a, onset * w.stage_b, onset * w.stage_c };
    const double direct = std::exp (w.direct + w.direct_rt * bounded + w.direct_size * size + w.direct_dens * density + w.direct_diff * diffusion);
    l.onsetLevel = { direct, direct };
    const double lead = w.lead > -20 ? std::exp (w.lead + w.lead_size * size) : 0.0;
    l.leadLevel = { lead, lead };
    l.leadMs = w.lead_ms;
    const double cross = std::max (0.0, w.cross_ms + w.cross_size * size), crossDb = w.cross_db + w.cross_diff * diffusion + w.cross_rt * bounded;
    l.pathMs = { { { 0, cross }, { cross, 0 } } };
    l.pathDb = { { { -crossDb / 2, crossDb / 2 }, { crossDb / 2, -crossDb / 2 } } };
    l.totalDelaySeconds = std::clamp (w.total * std::pow (rt, w.total_rt), 0.8, 4.2);
    l.scatterMs = w.scatter;
    l.delaySpread = w.spread;
    l.seed = std::uint64_t (w.seed);
    l.rolloffHz = std::min (w.roll_ratio * c.rolloffHz, 26000.0);
    l.ceilingHz = 18500;
    l.secondHz = w.roll_second > 0 ? std::min (w.roll_second * c.rolloffHz, 26000.0) : 0;
    const double amount = c.modulation < 0 ? 0.0 : std::min (1.0, (c.modulation + 1) / 11);
    const bool second = c.algorithm == Algorithm::v2;
    if (! second)
    {
        l.motion = amount > 0 ? 0.08 + 0.42 * amount : 0.0;
        l.motionHz = 0.2 + 0.4 * amount;
    }
    else if (amount > 0)
    {
        const double step = std::clamp (c.modulation / 10, 0.0, 1.0);
        l.stray = std::clamp ((c.modulation - 3) / 3, 0.35, 1.0);
        l.motion = 0.7 + 0.2 * step;
        l.onsetMotion = 0.7 + 0.1 * step;
        l.motionHz = 0.35 + 0.75 * step;
    }
    else
    {
        l.motion = 0.3 + 0.45 * std::clamp ((rt - 1.5) / 1.0, 0.0, 1.0);
        l.onsetMotion = 0.09 / l.motion;
        l.motionHz = 0.25;
    }
    s.echo = { c.delayMs, c.delayDb, c.delayModulation, 1.5 * c.rolloffHz };
    s.gate = { c.size, c.rolloffHz, laws.gate_lvl + c.reverbMix - 20, c.vlfCutDb };
    l.levelDb = w.lvl + w.lvl_rt * lnRt + w.lvl_size * size + w.lvl_dens * density + w.lvl_diff * diffusion + w.lvl_hf * std::log2 (c.rolloffHz / 6000)
                + w.lvl_lf * std::log2 (c.lfMultiply) + w.lvl_rt2 * lnRt * lnRt + w.lvl_damp * std::log2 (c.hfMultiply) + c.reverbMix - 20;
    const double lateTone[] { w.tone0, w.tone1, w.tone2, w.tone3, w.tone4, w.tone5, w.tone6, w.tone7, w.tone8, w.tone9 };
    const double earlyTone[] { e.tone0, e.tone1, e.tone2, e.tone3, e.tone4, e.tone5, e.tone6, e.tone7, e.tone8, e.tone9 };
    const double rtShift = bounded - std::log (2.0), sizeShift = size - 0.4;
    const double lateLow = w.tlo_rt * rtShift + w.tlo_size * sizeShift, lateHigh = w.thi_rt * rtShift + w.thi_size * sizeShift;
    const double earlyLow = e.tlo_rt * rtShift + e.tlo_size * sizeShift, earlyHigh = e.thi_rt * rtShift + e.thi_size * sizeShift;
    for (std::size_t k = 0; k < kOctaves; ++k)
    {
        const double hz = kOctaveHz[k];
        const double low = 1 / (1 + std::pow (hz / 300, 2)), high = 1 / (1 + std::pow (4000 / hz, 2));
        const double tone = lateTone[k] + vlfDb (hz, w.vlf_hz, w.vlf_slope, w.vlf_base, c.vlfCutDb) + low * lateLow + high * lateHigh;
        const double lead = w.onset_hf * std::log2 (hz / 1000) * (hz > 1000);
        for (std::size_t side = 0; side < 2; ++side)
        {
            l.lateToneDb[side][k] = tone;
            l.onsetToneDb[side][k] = tone + lead;
        }
        s.early.toneDb[k] = earlyTone[k] + vlfDb (hz, e.vlf_hz, e.vlf_slope, e.vlf_base, c.vlfCutDb) + low * earlyLow + high * earlyHigh;
    }
    s.lateDelayMs = c.preDelayMs + w.start_ms;

    s.early.pattern = c.earlySelect;
    s.early.burstMs = e.burst;
    s.early.smear = e.smear;
    s.early.rolloffHz = std::min (e.roll_ratio * 6000 * std::pow (c.earlyRolloffHz / 6000, e.roll_power), 26000.0);
    s.early.rolloffQ = e.roll_q;
    s.early.draws = std::max (1, int (std::lround (e.draws)));
    s.early.jitterMs = e.jitter;
    s.early.bassShare = e.bass_share;
    s.early.bassHz = e.bass_hz;
    s.early.secondRatio = e.second;
    s.early.levelDb = e.lvl + c.earlyMix - 20;
    const double earlySeeds[] { e.seed10, e.seed11, e.seed12, e.seed13, e.seed20, e.seed21, e.seed22, e.seed23, e.seed30, e.seed31, e.seed32, e.seed33, e.seed40, e.seed41, e.seed42, e.seed43, e.seed50, e.seed51, e.seed52, e.seed53, e.seed60, e.seed61, e.seed62, e.seed63 };
    for (std::size_t k = 0; k < std::size (earlySeeds); ++k) s.early.seeds[k / 4][k % 4] = std::uint64_t (earlySeeds[k]);
    return s;
}
}
