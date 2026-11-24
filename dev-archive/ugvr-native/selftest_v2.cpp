// selftest_v2.cpp -- checks the v2 additions (reader, 2026-11-24): eye rect shape, and the bYawOnly body rotation.
// No engine code. UnitCoords / R and OrthoRotation are re-typed from the SDK UnMath.h, as in selftest.cpp.
#include <stdio.h>
#include <math.h>
#include "ugvr_axes.h"
#include "ugvr_rect.h"

static const double PI_ = 3.14159265358979323846;
struct V { double x, y, z; };
static V add(V a, V b) { return V{ a.x + b.x, a.y + b.y, a.z + b.z }; }
static V mul(V a, double s) { return V{ a.x * s, a.y * s, a.z * s }; }
static double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
struct Rot { double P, Y, R; };
struct Coords { V X, Y, Z; };
static double rad(double u) { return u * PI_ / 32768.0; }
static Coords UnitDivRot(Rot r)
{
	double SR = sin(rad(r.R)), SP = sin(rad(r.P)), SY = sin(rad(r.Y));
	double CR = cos(rad(r.R)), CP = cos(rad(r.P)), CY = cos(rad(r.Y));
	V TX{ CP * CY, SR * SP * CY - CR * SY, -(CR * SP * CY + SR * SY) };
	V TY{ CP * SY, SR * SP * SY + CR * CY, CY * SR - CR * SP * SY };
	V TZ{ SP, -SR * CP, CR * CP };
	return Coords{ V{ TX.x, TY.x, TZ.x }, V{ TX.y, TY.y, TZ.y }, V{ TX.z, TY.z, TZ.z } };
}
static Rot OrthoRotation(const Coords& c)
{
	const double F = 32768.0 / PI_;
	Rot r{ atan2(c.X.z, sqrt(c.X.x * c.X.x + c.X.y * c.X.y)) * F, atan2(c.X.y, c.X.x) * F, 0 };
	V S = UnitDivRot(r).Y;
	r.R = atan2(dot(c.Z, S), dot(c.Y, S)) * F;
	return r;
}
static Rot ApplyYawOnly(Rot game, const float q[4])   // same as ApplyEye with bYawOnly=1
{
	game.P = 0; game.R = 0;
	Coords S = UnitDivRot(game);
	UgvrV3 f, r, u; ugvr_eye_basis_ue(q, f, r, u);
	Coords C{ add(add(mul(S.X, f.x), mul(S.Y, f.y)), mul(S.Z, f.z)),
	          add(add(mul(S.X, r.x), mul(S.Y, r.y)), mul(S.Z, r.z)),
	          add(add(mul(S.X, u.x), mul(S.Y, u.y)), mul(S.Z, u.z)) };
	return OrthoRotation(C);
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
	printf("%-62s got %9.3f want %9.3f %s\n", what, got, want, ok ? "ok" : "FAIL");
}
int main()
{
	const double U = 65536.0 / 360.0;
	float q[4];
	quat_axis(q, 1, 0, 0, 10);                                 // head pitched up 10 deg
	Rot o = ApplyYawOnly(Rot{ 25 * U, 70 * U, 3 * U }, q);      // game: pitch 25, yaw 70, roll 3
	expect("yaw-only: game pitch dropped, head pitch 10 kept", o.P, 10 * U, 0.5);
	expect("yaw-only: game yaw 70 kept", o.Y, 70 * U, 0.5);
	expect("yaw-only: game roll dropped", o.R, 0, 0.5);

	// Quest 3-like asymmetric eye fov (radians), 1280x720 backbuffer.
	float fov[4] = { -0.942f, 0.698f, 0.768f, -0.890f };
	double tH = ugvr_superset_tan(fov), tV = ugvr_superset_tan_v(fov);
	UgvrRect r = ugvr_eye_rect(1280, 720, tH, tV);
	expect("rect in 1280x720: full height", r.h, 720, 0);
	expect("rect in 1280x720: width = 720 * tH / tV", r.w, floor(720 * tH / tV + 0.5), 0);
	expect("rect shape matches the eye: (h/w) / (tV/tH)", ((double)r.h / r.w) / (tV / tH), 1.0, 0.002);
	UgvrRect s = ugvr_eye_rect(1024, 1024, tH, tV);
	expect("rect in 1024x1024: full width (this eye is wider than tall)", s.w, tH > tV ? 1024 : floor(1024 * tH / tV + 0.5), 0);
	UgvrRect t = ugvr_eye_rect(1280, 720, 1.0, 0.25);
	expect("wide eye in 1280x720: full width", t.w, 1280, 0);
	expect("wide eye in 1280x720: h = 1280*0.25", t.h, 320, 0);
	expect("rect anchored top-left", r.x + r.y + s.x + s.y, 0, 0);
	printf("eye fov tanH %.3f tanV %.3f -> 1280x720 rect %dx%d, 1024x1024 rect %dx%d\n", tH, tV, r.w, r.h, s.w, s.h);
	printf(fails ? "SELFTEST V2 FAILED (%d)\n" : "SELFTEST V2 OK\n", fails);
	return fails ? 1 : 0;
}
