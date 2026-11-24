// selftest.cpp -- numerical check of ugvr_axes.h against Unreal 1's own rotator maths (reader, 2026-11-24).
// No engine code is linked. UnitCoords / R and FCoords::OrthoRotation are re-typed here from the 227k_15 SDK
// Core/Inc/UnMath.h (operator/=(FRotator) lines 3105-3120, OrthoRotation lines 3580-3592), in doubles.
#include <stdio.h>
#include <math.h>
#include "ugvr_axes.h"

static const double PI_ = 3.14159265358979323846;
struct V { double x, y, z; };
static V add(V a, V b) { return V{ a.x + b.x, a.y + b.y, a.z + b.z }; }
static V mul(V a, double s) { return V{ a.x * s, a.y * s, a.z * s }; }
static double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
struct Rot { double P, Y, R; };          // Unreal units, 65536 = 360 deg
struct Coords { V X, Y, Z; };

static double rad(double u) { return u * PI_ / 32768.0; }
// GMath.UnitCoords / Rot  (UnMath.h 3105): axes = world forward, right, up of Rot
static Coords UnitDivRot(Rot r)
{
	double SR = sin(rad(r.R)), SP = sin(rad(r.P)), SY = sin(rad(r.Y));
	double CR = cos(rad(r.R)), CP = cos(rad(r.P)), CY = cos(rad(r.Y));
	V TX{ CP * CY, SR * SP * CY - CR * SY, -(CR * SP * CY + SR * SY) };
	V TY{ CP * SY, SR * SP * SY + CR * CY, CY * SR - CR * SP * SY };
	V TZ{ SP, -SR * CP, CR * CP };
	// UnitCoords *= T : each unit axis e_i becomes (e_i|TX, e_i|TY, e_i|TZ)
	return Coords{ V{ TX.x, TY.x, TZ.x }, V{ TX.y, TY.y, TZ.y }, V{ TX.z, TY.z, TZ.z } };
}
static Rot OrthoRotation(const Coords& c)   // UnMath.h 3580 (without the floor, to see exact values)
{
	const double F = 32768.0 / PI_;
	Rot r{ atan2(c.X.z, sqrt(c.X.x * c.X.x + c.X.y * c.X.y)) * F, atan2(c.X.y, c.X.x) * F, 0 };
	V S = UnitDivRot(r).Y;
	r.R = atan2(dot(c.Z, S), dot(c.Y, S)) * F;
	return r;
}
// Same composition as ApplyEye in UGVR.cpp
static void Apply(Rot game, const float q[4], const float p[3], double uu, Rot& out, V& dloc)
{
	Coords S = UnitDivRot(game);
	UgvrV3 f, r, u; ugvr_eye_basis_ue(q, f, r, u);
	Coords C{ add(add(mul(S.X, f.x), mul(S.Y, f.y)), mul(S.Z, f.z)),
	          add(add(mul(S.X, r.x), mul(S.Y, r.y)), mul(S.Z, r.z)),
	          add(add(mul(S.X, u.x), mul(S.Y, u.y)), mul(S.Z, u.z)) };
	out = OrthoRotation(C);
	UgvrV3 e = ugvr_eye_pos_ue(p);
	dloc = mul(add(add(mul(S.X, e.x), mul(S.Y, e.y)), mul(S.Z, e.z)), uu);
}
static void quat_axis(float q[4], double ax, double ay, double az, double deg)
{
	double h = deg * PI_ / 360.0, s = sin(h);
	q[0] = (float)(ax * s); q[1] = (float)(ay * s); q[2] = (float)(az * s); q[3] = (float)cos(h);
}
static int fails = 0;
static void expect(const char* what, double got, double want, double tol)
{
	bool ok = fabs(got - want) <= tol;
	if (!ok) fails++;
	printf("%-58s got %10.2f want %10.2f %s\n", what, got, want, ok ? "ok" : "FAIL");
}
int main()
{
	const float p0[3] = { 0, 0, 0 };
	float q[4]; Rot o; V d;
	const double U = 65536.0 / 360.0;        // units per degree

	quat_axis(q, 0, 1, 0, 0);
	Apply(Rot{ 2000, 12000, 0 }, q, p0, 50, o, d);
	expect("identity head keeps game pitch", o.P, 2000, 0.5);
	expect("identity head keeps game yaw", o.Y, 12000, 0.5);
	expect("identity head keeps zero roll", o.R, 0, 0.5);

	quat_axis(q, 0, 1, 0, -30);              // OpenXR: head turned 30 deg to the right (about +y, negative)
	Apply(Rot{ 0, 0, 0 }, q, p0, 50, o, d);
	expect("head yaw right 30 -> UE Yaw +30 deg", o.Y, 30 * U, 0.5);
	expect("  pitch stays 0", o.P, 0, 0.5);

	quat_axis(q, 1, 0, 0, 20);               // OpenXR: head pitched up 20 deg (about +x, positive)
	Apply(Rot{ 0, 0, 0 }, q, p0, 50, o, d);
	expect("head pitch up 20 -> UE Pitch +20 deg", o.P, 20 * U, 0.5);

	quat_axis(q, 0, 0, 1, -15);              // OpenXR: right ear down 15 deg (about +z, negative)
	Apply(Rot{ 0, 0, 0 }, q, p0, 50, o, d);
	expect("right ear down 15 -> UE Roll +15 deg (right vector goes down)", o.R, 15 * U, 0.5);

	const float pr[3] = { 0.032f, 0, 0 };    // right eye, 32 mm to the right
	quat_axis(q, 0, 1, 0, 0);
	Apply(Rot{ 0, 16384, 0 }, q, pr, 50, o, d);   // game looking along +Y (yaw 90): game right is -X
	expect("eye +x 0.032 m, game yaw 90 -> dLoc.X = -1.6 UU", d.x, -1.6, 1e-4);
	expect("  dLoc.Y = 0", d.y, 0, 1e-4);
	const float pu[3] = { 0, 0.1f, -0.2f };  // head 0.1 m up and 0.2 m forward
	Apply(Rot{ 0, 0, 0 }, q, pu, 50, o, d);
	expect("head 0.2 m forward -> dLoc.X = +10 UU", d.x, 10, 1e-3);
	expect("head 0.1 m up -> dLoc.Z = +5 UU", d.z, 5, 1e-3);

	// Composition R_game * E: game pitch 30 deg, head yaw right 30 deg. The final forward must be the head forward
	// expressed in the game frame. Check by rebuilding the axes of the result rotator.
	quat_axis(q, 0, 1, 0, -30);
	Rot g{ 30 * U, 40 * U, 0 };
	Apply(g, q, p0, 50, o, d);
	Coords Sg = UnitDivRot(g), So = UnitDivRot(o);
	double c30 = cos(30 * PI_ / 180), s30 = sin(30 * PI_ / 180);
	V wantF = add(mul(Sg.X, c30), mul(Sg.Y, s30));
	V wantR = add(mul(Sg.X, -s30), mul(Sg.Y, c30));
	expect("composite: forward matches R_game*E (dot)", dot(So.X, wantF), 1, 1e-6);
	expect("composite: right matches R_game*E (dot)", dot(So.Y, wantR), 1, 1e-6);
	expect("composite: up matches game up (dot)", dot(So.Z, Sg.Z), 1, 1e-6);

	float fov[4] = { -0.9f, 0.7f, 0.8f, -0.85f };
	expect("superset tan of L=-0.9 R=0.7 is tan(0.9)*1000", ugvr_superset_tan(fov) * 1000, tan(0.9) * 1000, 1e-3);

	printf(fails ? "SELFTEST FAILED (%d)\n" : "SELFTEST OK\n", fails);
	return fails ? 1 : 0;
}
