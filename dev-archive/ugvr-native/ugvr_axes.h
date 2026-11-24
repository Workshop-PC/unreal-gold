// ugvr_axes.h -- OpenXR -> Unreal 1 axis conversion (reader, 2026-11-24). Pure maths, no engine headers,
// so selftest.cpp can check it on its own.
//
// OpenXR LOCAL / view space: right-handed, +x right, +y up, -z forward, metres.
// Unreal 1 world: X forward, Y right, Z up. That is left-handed (forward x right = down in right-handed maths).
// Vector map (a reflection, det = -1, so it also flips handedness):   ue = M * xr = ( -z, x, y )
// A rotation in XR space becomes R_ue = M * R_xr * M^T. Conjugation by a reflection is still a proper rotation
// (det +1), so no angle signs are flipped by hand. Instead we rotate the three XR basis directions (forward
// (0,0,-1), right (1,0,0), up (0,1,0)) by the XR quaternion and map each result with M. That gives the eye's
// forward, right and up in UE axes (X fwd, Y right, Z up), relative to the game view.
#pragma once
#include <math.h>

struct UgvrV3 { double x, y, z; };

// Rotate v by unit quaternion q = (x, y, z, w) (active rotation, OpenXR convention).
inline UgvrV3 ugvr_qrot(const float q[4], UgvrV3 v)
{
	const double qx = q[0], qy = q[1], qz = q[2], qw = q[3];
	// t = 2 * cross(q.xyz, v);  v' = v + w*t + cross(q.xyz, t)
	const double tx = 2.0 * (qy * v.z - qz * v.y);
	const double ty = 2.0 * (qz * v.x - qx * v.z);
	const double tz = 2.0 * (qx * v.y - qy * v.x);
	return UgvrV3{ v.x + qw * tx + (qy * tz - qz * ty),
	               v.y + qw * ty + (qz * tx - qx * tz),
	               v.z + qw * tz + (qx * ty - qy * tx) };
}
inline UgvrV3 ugvr_xr2ue(UgvrV3 a) { return UgvrV3{ -a.z, a.x, a.y }; }

// Eye basis in UE axes, relative to the game view: f = forward, r = right, u = up.
inline void ugvr_eye_basis_ue(const float q[4], UgvrV3& f, UgvrV3& r, UgvrV3& u)
{
	f = ugvr_xr2ue(ugvr_qrot(q, UgvrV3{ 0, 0, -1 }));
	r = ugvr_xr2ue(ugvr_qrot(q, UgvrV3{ 1, 0, 0 }));
	u = ugvr_xr2ue(ugvr_qrot(q, UgvrV3{ 0, 1, 0 }));
}
// Eye position in UE axes (units: metres, multiply by UUPerMetre).
inline UgvrV3 ugvr_eye_pos_ue(const float p[3]) { return ugvr_xr2ue(UgvrV3{ p[0], p[1], p[2] }); }

static const double UGVR_MIN_HALF_TAN = 0.01;   // about 0.6 deg half angle
static const double UGVR_MAX_HALF_TAN = 11.43;  // about 85 deg half angle (FovAngle 170, the engine's own SetDesiredFOV clamp)

// Symmetric superset of an asymmetric OpenXR fov (L R U D radians): the half-width tangent.
inline double ugvr_superset_tan(const float fov[4])
{
	double a = tan(-(double)fov[0]), b = tan((double)fov[1]);
	double t = a > b ? a : b;
	if (t < UGVR_MIN_HALF_TAN) t = UGVR_MIN_HALF_TAN;
	if (t > UGVR_MAX_HALF_TAN) t = UGVR_MAX_HALF_TAN;
	return t;
}
