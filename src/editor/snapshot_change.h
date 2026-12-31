#pragma once

#include <godot_cpp/variant/dictionary.hpp>

namespace em {

godot::Dictionary make_change(const godot::Dictionary &p_before, const godot::Dictionary &p_after);
bool apply_change(godot::Dictionary &r_snapshot, const godot::Dictionary &p_change, bool p_forward);

} // namespace em
