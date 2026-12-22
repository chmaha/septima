#pragma once

#include "Controls.h"
#include "EarlyField.h"
#include "EchoFeed.h"
#include "GateField.h"
#include "LateEngine.h"
#include "LawTable.h"

namespace reverb
{
struct EngineSettings
{
    LateSettings late;
    FieldSettings early;
    EchoSettings echo;
    GateSettings gate;
    double lateDelayMs = 0;
};

double decaySeconds (const Controls& c, const LateLaws& laws, double hz);
EngineSettings engineSettings (const Controls& c, const Laws& laws = factoryLaws());
}
