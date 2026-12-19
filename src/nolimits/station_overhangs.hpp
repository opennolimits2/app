#pragma once

namespace nolimits {

struct NLSection;

inline constexpr auto WIDE_OVERHANG = 3.45;
inline constexpr auto NARROW_OVERHANG = 1.95;

double left_overhang_of_owner(NLSection const* owner, bool double_sided);
double right_overhang_of_owner(NLSection const* owner, bool double_sided);

}
