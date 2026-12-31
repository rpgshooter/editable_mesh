#include "../src/editor/grid_snap.h"

#include <cmath>
#include <cstdio>

using namespace em::editor;

static int failures = 0;

static void expect(const Vector3 &p_got, const Vector3 &p_want, const char *p_label) {
	if (std::abs(p_got.x - p_want.x) > 1e-5 || std::abs(p_got.y - p_want.y) > 1e-5 || std::abs(p_got.z - p_want.z) > 1e-5) {
		std::printf("FAIL %s: got (%g, %g, %g) want (%g, %g, %g)\n", p_label, p_got.x, p_got.y, p_got.z, p_want.x, p_want.y, p_want.z);
		failures++;
	}
}

int main() {
	const Vector3 anchor(0.13f, 0.5f, -0.27f);

	expect(anchor + grid_snap_delta(anchor, Vector3(0.31f, 0.04f, 0.02f), SnapConstraint::FREE, -1, Vector3(), 0.25f), Vector3(0.5f, 0.5f, -0.25f), "free lands on grid");

	const Vector3 axis_x(1, 0, 0);
	expect(grid_snap_delta(anchor, Vector3(0.4f, 0, 0), SnapConstraint::AXIS, 0, axis_x, 0.25f), Vector3(0.37f, 0, 0), "world X axis snaps x only");

	const Vector3 tilted = Vector3(1, 1, 0).normalized();
	expect(grid_snap_delta(anchor, tilted * 0.33f, SnapConstraint::AXIS, -1, tilted, 0.25f), tilted * 0.25f, "custom axis snaps distance");

	const Vector3 axis_y(0, 1, 0);
	expect(grid_snap_delta(anchor, Vector3(0.3f, 0, 0.3f), SnapConstraint::PLANE, 1, axis_y, 0.5f), Vector3(0.37f, 0, 0.27f), "world plane snaps the in-plane axes");

	expect(grid_snap_delta(anchor, Vector3(0.3f, 0.1f, 0), SnapConstraint::FREE, -1, Vector3(), 0), Vector3(0.3f, 0.1f, 0), "zero grid disables snap");

	std::printf("%s\n", failures ? "grid snap tests failed" : "grid snap tests passed");
	return failures ? 1 : 0;
}
