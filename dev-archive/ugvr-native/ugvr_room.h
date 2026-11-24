// ugvr_room.h -- room-scale maths for UGVR v4 (pure C++, no engine headers, so selftest_v4.cpp can test it).
//
// Model:
// - The headset's tracking space (OpenXR: x right, y up, z back, metres) has a floating "anchor": the head
//   position the pawn's centre currently stands for.
// - Each frame:
//     offset = head - anchor (horizontal only)
//     the pawn is asked to move by offset (turned into world units by the body yaw)
//     the anchor advances by what the pawn really moved
// - Whatever was blocked stays as a residual, used as the camera offset, and is clamped to a small radius.
// - Vertical is never moved; it stays a camera offset as before.
#pragma once
#include <math.h>

struct UgvrRoom
{
	double ax, az;       // anchor, tracking-space x and z (metres)
	double lx, lz;       // last head x, z (for jump detection)
	int    valid;
};

inline void ugvr_room_reset(UgvrRoom& r, double hx, double hz)
{
	r.ax = hx; r.az = hz; r.lx = hx; r.lz = hz; r.valid = 1;
}

// Head jumped more than maxStep metres since the last frame (recentre, tracking loss): shift the anchor by the same
// jump so the residual is kept and the pawn is not teleported. Returns 1 if it did.
inline int ugvr_room_jump(UgvrRoom& r, double hx, double hz, double maxStep)
{
	const double dx = hx - r.lx, dz = hz - r.lz;
	r.lx = hx; r.lz = hz;
	if (dx * dx + dz * dz <= maxStep * maxStep)
		return 0;
	r.ax += dx; r.az += dz;
	return 1;
}

// Wanted move relative to the body: fwd/right metres (UE axes: fwd = -z_xr, right = x_xr).
inline void ugvr_room_offset(const UgvrRoom& r, double hx, double hz, double& fwd, double& right)
{
	fwd   = -(hz - r.az);
	right =  (hx - r.ax);
}

// What the pawn really moved, relative to the body (fwd/right metres): advance the anchor by it.
inline void ugvr_room_advance(UgvrRoom& r, double movedFwd, double movedRight)
{
	r.ax += movedRight;
	r.az -= movedFwd;
}

// Keep the residual (head - anchor) inside maxRes metres: past it the camera stops instead of entering the wall.
inline void ugvr_room_clamp(UgvrRoom& r, double hx, double hz, double maxRes)
{
	const double ox = hx - r.ax, oz = hz - r.az;
	const double d = sqrt(ox * ox + oz * oz);
	if (d > maxRes && d > 0)
	{
		const double k = (d - maxRes) / d;
		r.ax += ox * k;
		r.az += oz * k;
	}
}

// Body yaw (UE rotator units, 65536 = 360 deg) to horizontal world axes. UE is left-handed with Z up:
// yaw 0 -> fwd (1,0), right (0,1); yaw 16384 -> fwd (0,1), right (-1,0).
inline void ugvr_yaw_axes(int yaw, double& fx, double& fy, double& rx, double& ry)
{
	const double a = (double)(yaw & 65535) * (2.0 * 3.14159265358979323846 / 65536.0);
	fx = cos(a); fy = sin(a);
	rx = -fy;    ry = fx;
}

// Body-relative fwd/right metres -> world delta in game units (horizontal).
inline void ugvr_room_world(int yaw, double fwd, double right, double uuPerMetre, double& wx, double& wy)
{
	double fx, fy, rx, ry;
	ugvr_yaw_axes(yaw, fx, fy, rx, ry);
	wx = (fx * fwd + rx * right) * uuPerMetre;
	wy = (fy * fwd + ry * right) * uuPerMetre;
}

// World delta in game units (horizontal part) -> body-relative fwd/right metres.
inline void ugvr_room_body(int yaw, double wx, double wy, double uuPerMetre, double& fwd, double& right)
{
	double fx, fy, rx, ry;
	ugvr_yaw_axes(yaw, fx, fy, rx, ry);
	fwd   = (wx * fx + wy * fy) / uuPerMetre;
	right = (wx * rx + wy * ry) / uuPerMetre;
}
