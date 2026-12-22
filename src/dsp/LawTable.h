#pragma once

#include <string>

namespace reverb
{
struct LateLaws
{
    double lf_ratio = 0;
    double lf_order = 0;
    double hf_ratio = 0;
    double lf_power = 0;
    double air = 0;
    double air_order = 0;
    double loop = 0.3;
    double loop_rt = 0;
    double floor_ratio = 1;
    double lf_less = 0;
    double scale = 0;
    double hf_power = 0;
    double hf_sat = 0;
    double floor = 0;
    double floor_sharp = 0;
    double lf_short = 0;
    double onset = 0;
    double onset_rt = 0;
    double onset_size = 0;
    double onset_dens = 0;
    double onset_diff = 0;
    double stage_a = 0;
    double stage_b = 0;
    double stage_c = 0;
    double lead = -30;
    double lead_size = 0;
    double lead_ms = 0;
    double direct = 0;
    double direct_rt = 0;
    double direct_size = 0;
    double direct_dens = 0;
    double direct_diff = 0;
    double cross_ms = 0;
    double cross_size = 0;
    double cross_db = 0;
    double cross_diff = 0;
    double cross_rt = 0;
    double total = 0;
    double total_rt = 0;
    double scatter = 0;
    double spread = 0;
    double onset_hf = 0;
    double roll_ratio = 0;
    double lvl = 0;
    double lvl_rt = 0;
    double lvl_size = 0;
    double lvl_dens = 0;
    double lvl_diff = 0;
    double lvl_hf = 0;
    double lvl_lf = 0;
    double lvl_rt2 = 0;
    double lvl_damp = 0;
    double roll_second = 0;
    double seed = 1;
    double start_ms = 0;
    double tone0 = 0;
    double tone1 = 0;
    double tone2 = 0;
    double tone3 = 0;
    double tone4 = 0;
    double tone5 = 0;
    double tone6 = 0;
    double tone7 = 0;
    double tone8 = 0;
    double tone9 = 0;
    double vlf_hz = 0;
    double vlf_slope = 0;
    double vlf_base = 0;
    double tlo_rt = 0;
    double tlo_size = 0;
    double thi_rt = 0;
    double thi_size = 0;
};

struct EarlyLaws
{
    double roll_ratio = 0;
    double roll_power = 1;
    double roll_q = 0;
    double second = 0;
    double smear = 0;
    double draws = 1;
    double jitter = 0;
    double bass_share = 0;
    double bass_hz = 250;
    double burst = 0;
    double lvl = 0;
    double vlf_slope = 0;
    double vlf_base = 0;
    double vlf_hz = 0;
    double seed10 = 1;
    double seed11 = 1;
    double seed12 = 1;
    double seed13 = 1;
    double seed20 = 1;
    double seed21 = 1;
    double seed22 = 1;
    double seed23 = 1;
    double seed30 = 1;
    double seed31 = 1;
    double seed32 = 1;
    double seed33 = 1;
    double seed40 = 1;
    double seed41 = 1;
    double seed42 = 1;
    double seed43 = 1;
    double seed50 = 1;
    double seed51 = 1;
    double seed52 = 1;
    double seed53 = 1;
    double seed60 = 1;
    double seed61 = 1;
    double seed62 = 1;
    double seed63 = 1;
    double tone0 = 0;
    double tone1 = 0;
    double tone2 = 0;
    double tone3 = 0;
    double tone4 = 0;
    double tone5 = 0;
    double tone6 = 0;
    double tone7 = 0;
    double tone8 = 0;
    double tone9 = 0;
    double tlo_rt = 0;
    double tlo_size = 0;
    double thi_rt = 0;
    double thi_size = 0;
};

struct Laws
{
    LateLaws late[2];
    EarlyLaws early;
    double gate_lvl = -5.8;

    double* find (const std::string& name);
};

const Laws& factoryLaws();
}
