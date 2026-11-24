// ugvr_rect.h -- per-eye picture shape (reader, 2026-11-24, v2). Pure maths, no engine headers.
//
// UE1 projection (measured, FSceneNode::ComputeRenderSize and ICBIN SetSceneNode): symmetric, built from the
// horizontal FovAngle. tan(vertical half) = tan(horizontal half) * Y / X.
// So an eye that needs half-tangents tH (horizontal) and tV (vertical) needs a picture with Y / X = tV / tH.
// The largest such rectangle inside the BX x BY backbuffer is anchored at the top-left (Frame XB = YB = 0).
#pragma once
#include <math.h>

struct UgvrRect { int x, y, w, h; };

// Vertical superset half-tangent of an OpenXR fov (L R U D radians).
inline double ugvr_superset_tan_v(const float fov[4])
{
	double a = tan((double)fov[2]), b = tan(-(double)fov[3]);
	double t = a > b ? a : b;
	if (t < 0.01) t = 0.01;
	if (t > 11.43) t = 11.43;
	return t;
}

// Largest rect with h / w == tV / tH that fits in bx x by, anchored at (0, 0). Minimum 16 x 16.
inline UgvrRect ugvr_eye_rect(int bx, int by, double tH, double tV)
{
	UgvrRect r{ 0, 0, bx, by };
	if (bx <= 0 || by <= 0 || tH <= 0 || tV <= 0)
		return r;
	const double want = tV / tH;                  // h / w
	if ((double)by / (double)bx >= want)          // backbuffer is taller than needed: full width
	{
		r.w = bx;
		r.h = (int)floor(bx * want + 0.5);
	}
	else                                          // backbuffer is wider than needed: full height
	{
		r.h = by;
		r.w = (int)floor(by / want + 0.5);
	}
	if (r.w > bx) r.w = bx;
	if (r.h > by) r.h = by;
	if (r.w < 16) r.w = 16;
	if (r.h < 16) r.h = 16;
	return r;
}
