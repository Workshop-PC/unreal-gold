// selftest_v4.cpp -- checks the room-scale maths in ugvr_room.h (no engine code). Prints SELFTEST V4 OK on success.
#include <stdio.h>
#include <math.h>
#include "ugvr_room.h"

static int Bad = 0;
static void Check(const char* what, double got, double want, double tol = 1e-6)
{
	const int ok = fabs(got - want) <= tol;
	printf("%-62s got %10.5f want %10.5f %s\n", what, got, want, ok ? "ok" : "FAIL");
	if (!ok) Bad++;
}

// One frame of the v4 loop with a fake pawn that can move at most 'allowFwd' metres forward (wall ahead).
static void Frame(UgvrRoom& r, int yaw, double hx, double hz, double allowFwd, double maxRes, double uu,
	double& pawnX, double& pawnY)
{
	ugvr_room_jump(r, hx, hz, 0.5);
	double f, rt, wx, wy;
	ugvr_room_offset(r, hx, hz, f, rt);
	if (f > allowFwd) f = allowFwd;                  // the wall: MoveActor stops short
	ugvr_room_world(yaw, f, rt, uu, wx, wy);
	pawnX += wx; pawnY += wy;
	double mf, mr;
	ugvr_room_body(yaw, wx, wy, uu, mf, mr);
	ugvr_room_advance(r, mf, mr);
	ugvr_room_clamp(r, hx, hz, maxRes);
}

int main()
{
	const double UU = 50.0;
	double fx, fy, rx, ry;
	ugvr_yaw_axes(0, fx, fy, rx, ry);
	Check("yaw 0: fwd x", fx, 1); Check("yaw 0: right y", ry, 1);
	ugvr_yaw_axes(16384, fx, fy, rx, ry);
	Check("yaw 16384: fwd y (UnitCoords/R XAxis = (cosY, sinY, 0))", fy, 1);
	Check("yaw 16384: right x (YAxis = (-sinY, cosY, 0))", rx, -1);

	// Free walk: head steps 0.3 m forward (xr z -0.3) and 0.1 m right; the pawn follows fully, residual 0.
	UgvrRoom r; ugvr_room_reset(r, 0, 0);
	double px = 0, py = 0;
	Frame(r, 0, 0.1, -0.3, 1e9, 0.15, UU, px, py);
	Check("free walk yaw 0: pawn x = 0.3 m fwd * 50", px, 15);
	Check("free walk yaw 0: pawn y = 0.1 m right * 50", py, 5);
	double f, rt; ugvr_room_offset(r, 0.1, -0.3, f, rt);
	Check("free walk: residual fwd", f, 0); Check("free walk: residual right", rt, 0);

	// Same step with body yaw 90 deg: world forward is +Y, right is -X.
	ugvr_room_reset(r, 0, 0); px = py = 0;
	Frame(r, 16384, 0.1, -0.3, 1e9, 0.15, UU, px, py);
	Check("free walk yaw 16384: pawn y = 15", py, 15);
	Check("free walk yaw 16384: pawn x = -5", px, -5);

	// Wall 0.1 m ahead: head goes 0.4 m forward. Pawn moves 0.1, residual 0.3 clamped to 0.15.
	ugvr_room_reset(r, 0, 0); px = py = 0;
	Frame(r, 0, 0, -0.4, 0.1, 0.15, UU, px, py);
	Check("wall: pawn x = 0.1 m * 50", px, 5);
	ugvr_room_offset(r, 0, -0.4, f, rt);
	Check("wall: residual fwd clamped to 0.15", f, 0.15);
	// Head steps back 0.15 m: residual used up first, pawn does not move back.
	const double px0 = px;
	Frame(r, 0, 0, -0.25, 0.0, 0.15, UU, px, py);
	ugvr_room_offset(r, 0, -0.25, f, rt);
	Check("wall, step back 0.15: residual 0", f, 0);
	Check("wall, step back 0.15: pawn did not move", px, px0);

	// Recentre: head jumps 2 m in one frame -> anchor follows, pawn does not teleport, residual kept.
	ugvr_room_reset(r, 0, 0); px = py = 0;
	Frame(r, 0, 0.05, 0, 1e9, 0.15, UU, px, py);
	Frame(r, 0, 2.05, 0, 1e9, 0.15, UU, px, py);
	Check("recentre jump 2 m: pawn y only from the first 0.05 m", py, 2.5);

	// Round trip body <-> world at an odd yaw.
	double wx, wy, bf, br;
	ugvr_room_world(5000, 0.37, -0.21, UU, wx, wy);
	ugvr_room_body(5000, wx, wy, UU, bf, br);
	Check("round trip yaw 5000: fwd", bf, 0.37); Check("round trip yaw 5000: right", br, -0.21);

	printf(Bad ? "SELFTEST V4 FAILED (%d)\n" : "SELFTEST V4 OK\n", Bad);
	return Bad ? 1 : 0;
}
