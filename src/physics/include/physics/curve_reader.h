#pragma once

// How a component reads one of the car's .lut files (power.lut,
// tcurve_*.lut, …): from data.acd or the data/ folder, by name. The caller
// knows where the car's data is; the components only name the file.

#include "config/curve.h"

#include <functional>
#include <optional>
#include <string>

namespace oac::physics {

using CurveReader = std::function<std::optional<config::Curve>(const std::string& name)>;

} // namespace oac::physics
