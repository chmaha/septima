#include "LawTable.h"

#include <map>

namespace reverb
{
namespace
{
const std::map<std::string, double LateLaws::*>& lateNames()
{
    static const std::map<std::string, double LateLaws::*> names {
        { "lf_ratio", &LateLaws::lf_ratio },
        { "lf_order", &LateLaws::lf_order },
        { "hf_ratio", &LateLaws::hf_ratio },
        { "lf_power", &LateLaws::lf_power },
        { "air", &LateLaws::air },
        { "air_order", &LateLaws::air_order },
        { "loop", &LateLaws::loop },
        { "loop_rt", &LateLaws::loop_rt },
        { "floor_ratio", &LateLaws::floor_ratio },
        { "lf_less", &LateLaws::lf_less },
        { "scale", &LateLaws::scale },
        { "hf_power", &LateLaws::hf_power },
        { "hf_sat", &LateLaws::hf_sat },
        { "floor", &LateLaws::floor },
        { "floor_sharp", &LateLaws::floor_sharp },
        { "lf_short", &LateLaws::lf_short },
        { "onset", &LateLaws::onset },
        { "onset_rt", &LateLaws::onset_rt },
        { "onset_size", &LateLaws::onset_size },
        { "onset_dens", &LateLaws::onset_dens },
        { "onset_diff", &LateLaws::onset_diff },
        { "stage_a", &LateLaws::stage_a },
        { "stage_b", &LateLaws::stage_b },
        { "stage_c", &LateLaws::stage_c },
        { "lead", &LateLaws::lead },
        { "lead_size", &LateLaws::lead_size },
        { "lead_ms", &LateLaws::lead_ms },
        { "direct", &LateLaws::direct },
        { "direct_rt", &LateLaws::direct_rt },
        { "direct_size", &LateLaws::direct_size },
        { "direct_dens", &LateLaws::direct_dens },
        { "direct_diff", &LateLaws::direct_diff },
        { "cross_ms", &LateLaws::cross_ms },
        { "cross_size", &LateLaws::cross_size },
        { "cross_db", &LateLaws::cross_db },
        { "cross_diff", &LateLaws::cross_diff },
        { "cross_rt", &LateLaws::cross_rt },
        { "total", &LateLaws::total },
        { "total_rt", &LateLaws::total_rt },
        { "scatter", &LateLaws::scatter },
        { "spread", &LateLaws::spread },
        { "onset_hf", &LateLaws::onset_hf },
        { "roll_ratio", &LateLaws::roll_ratio },
        { "lvl", &LateLaws::lvl },
        { "lvl_rt", &LateLaws::lvl_rt },
        { "lvl_size", &LateLaws::lvl_size },
        { "lvl_dens", &LateLaws::lvl_dens },
        { "lvl_diff", &LateLaws::lvl_diff },
        { "lvl_hf", &LateLaws::lvl_hf },
        { "lvl_lf", &LateLaws::lvl_lf },
        { "lvl_rt2", &LateLaws::lvl_rt2 },
        { "lvl_damp", &LateLaws::lvl_damp },
        { "roll_second", &LateLaws::roll_second },
        { "seed", &LateLaws::seed },
        { "start_ms", &LateLaws::start_ms },
        { "tone0", &LateLaws::tone0 },
        { "tone1", &LateLaws::tone1 },
        { "tone2", &LateLaws::tone2 },
        { "tone3", &LateLaws::tone3 },
        { "tone4", &LateLaws::tone4 },
        { "tone5", &LateLaws::tone5 },
        { "tone6", &LateLaws::tone6 },
        { "tone7", &LateLaws::tone7 },
        { "tone8", &LateLaws::tone8 },
        { "tone9", &LateLaws::tone9 },
        { "vlf_hz", &LateLaws::vlf_hz },
        { "vlf_slope", &LateLaws::vlf_slope },
        { "vlf_base", &LateLaws::vlf_base },
        { "tlo_rt", &LateLaws::tlo_rt },
        { "tlo_size", &LateLaws::tlo_size },
        { "thi_rt", &LateLaws::thi_rt },
        { "thi_size", &LateLaws::thi_size },
    };
    return names;
}

const std::map<std::string, double EarlyLaws::*>& earlyNames()
{
    static const std::map<std::string, double EarlyLaws::*> names {
        { "roll_ratio", &EarlyLaws::roll_ratio },
        { "roll_q", &EarlyLaws::roll_q },
        { "roll_power", &EarlyLaws::roll_power },
        { "draws", &EarlyLaws::draws },
        { "jitter", &EarlyLaws::jitter },
        { "bass_share", &EarlyLaws::bass_share },
        { "bass_hz", &EarlyLaws::bass_hz },
        { "second", &EarlyLaws::second },
        { "smear", &EarlyLaws::smear },
        { "burst", &EarlyLaws::burst },
        { "lvl", &EarlyLaws::lvl },
        { "vlf_slope", &EarlyLaws::vlf_slope },
        { "vlf_base", &EarlyLaws::vlf_base },
        { "tlo_rt", &EarlyLaws::tlo_rt },
        { "tlo_size", &EarlyLaws::tlo_size },
        { "thi_rt", &EarlyLaws::thi_rt },
        { "thi_size", &EarlyLaws::thi_size },
        { "vlf_hz", &EarlyLaws::vlf_hz },
        { "seed10", &EarlyLaws::seed10 },
        { "seed11", &EarlyLaws::seed11 },
        { "seed12", &EarlyLaws::seed12 },
        { "seed13", &EarlyLaws::seed13 },
        { "seed20", &EarlyLaws::seed20 },
        { "seed21", &EarlyLaws::seed21 },
        { "seed22", &EarlyLaws::seed22 },
        { "seed23", &EarlyLaws::seed23 },
        { "seed30", &EarlyLaws::seed30 },
        { "seed31", &EarlyLaws::seed31 },
        { "seed32", &EarlyLaws::seed32 },
        { "seed33", &EarlyLaws::seed33 },
        { "seed40", &EarlyLaws::seed40 },
        { "seed41", &EarlyLaws::seed41 },
        { "seed42", &EarlyLaws::seed42 },
        { "seed43", &EarlyLaws::seed43 },
        { "seed50", &EarlyLaws::seed50 },
        { "seed51", &EarlyLaws::seed51 },
        { "seed52", &EarlyLaws::seed52 },
        { "seed53", &EarlyLaws::seed53 },
        { "seed60", &EarlyLaws::seed60 },
        { "seed61", &EarlyLaws::seed61 },
        { "seed62", &EarlyLaws::seed62 },
        { "seed63", &EarlyLaws::seed63 },
        { "tone0", &EarlyLaws::tone0 },
        { "tone1", &EarlyLaws::tone1 },
        { "tone2", &EarlyLaws::tone2 },
        { "tone3", &EarlyLaws::tone3 },
        { "tone4", &EarlyLaws::tone4 },
        { "tone5", &EarlyLaws::tone5 },
        { "tone6", &EarlyLaws::tone6 },
        { "tone7", &EarlyLaws::tone7 },
        { "tone8", &EarlyLaws::tone8 },
        { "tone9", &EarlyLaws::tone9 },
    };
    return names;
}
}

double* Laws::find (const std::string& name)
{
    const auto at = name.find ('_');
    if (at == std::string::npos) return nullptr;
    const auto group = name.substr (0, at), key = name.substr (at + 1);
    if (group == "er")
    {
        const auto it = earlyNames().find (key);
        return it == earlyNames().end() ? nullptr : &(early.*(it->second));
    }
    const auto it = lateNames().find (key);
    return it == lateNames().end() ? nullptr : &(late[group == "v2" ? 1 : 0].*(it->second));
}

const Laws& factoryLaws()
{
    static const Laws laws = [] {
        Laws l;
        const std::pair<const char*, double> values[] {
#include "FactoryLaws.inc"
        };
        for (const auto& [name, value] : values)
            if (auto* p = l.find (name)) *p = value;
        return l;
    }();
    return laws;
}
}
