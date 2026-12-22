#pragma once

namespace reverb
{
enum class Algorithm { v1, v2, nonlinear };

struct Controls
{
    Algorithm algorithm = Algorithm::v1;
    double reverbTime = 2.2;
    double size = 28;
    double preDelayMs = 10;
    double diffusion = 7;
    double density = 2;
    double modulation = 4;
    double rolloffHz = 5200;
    double hfMultiply = 0.75;
    double hfCrossoverHz = 3200;
    double lfMultiply = 1.2;
    double lfCrossoverHz = 800;
    double vlfCutDb = -12;
    double earlyMix = 7;
    double reverbMix = 20;
    double earlyRolloffHz = 10800;
    int earlySelect = 13;
    double delayMs = 100;
    double delayDb = -21;
    double delayModulation = 0;
};
}
