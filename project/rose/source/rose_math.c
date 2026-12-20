
/*
 *   Source [rose_math.c]
 */

#include "rose_internal.h"
#include <math.h>

static constexpr float ROSE_DEG_TO_RAD = 3.1415927f / 180.0f;
static constexpr float ROSE_EPSILON    = 1e-8f;

float ROSE_Clamp(const float value, const float min, const float max)
{
	if (value < min) return min;
	if (value > max) return max;
	return value;
}

float ROSE_Lerp(const float begin, const float end, const float t)
{
	return begin + ((end - begin) * t);
}

ROSE_Vec2 ROSE_Vec2Add(const ROSE_Vec2 vec_a, const ROSE_Vec2 vec_b)
{
	return (ROSE_Vec2) {
		.x = vec_a.x + vec_b.x,
		.y = vec_a.y + vec_b.y,
	};
}

ROSE_Vec2 ROSE_Vec2Sub(const ROSE_Vec2 vec_a, const ROSE_Vec2 vec_b)
{
	return (ROSE_Vec2) {
		.x = vec_a.x - vec_b.x,
		.y = vec_a.y - vec_b.y,
	};
}

ROSE_Vec2 ROSE_Vec2Scale(const ROSE_Vec2 vec, const float scale)
{
	return (ROSE_Vec2) {
		.x = vec.x * scale,
		.y = vec.y * scale,
	};
}

ROSE_Vec2 ROSE_Vec2Lerp(const ROSE_Vec2 begin, const ROSE_Vec2 end, const float t)
{
	return ROSE_Vec2Add(begin, ROSE_Vec2Scale(ROSE_Vec2Sub(end, begin), t));
}

float ROSE_Vec2Dot(const ROSE_Vec2 vec_a, const ROSE_Vec2 vec_b)
{
	return
		(vec_a.x * vec_b.x) +
		(vec_a.y * vec_b.y);
}

float ROSE_Vec2Cross(const ROSE_Vec2 vec_a, const ROSE_Vec2 vec_b)
{
	return
		(vec_a.x * vec_b.y) -
		(vec_a.y * vec_b.x);
}

ROSE_Vec2 ROSE_Vec2Normalize(const ROSE_Vec2 vec)
{
	const float length = ROSE_Vec2Length(vec);
	
	if (length < ROSE_EPSILON) {
		return ROSE_VEC2_ZERO;
	}
	
	return ROSE_Vec2Scale(vec, 1.0f / length);
}

float ROSE_Vec2LengthSquared(const ROSE_Vec2 vec)
{
	return ROSE_Vec2Dot(vec, vec);
}

float ROSE_Vec2Length(const ROSE_Vec2 vec)
{
	return sqrtf(ROSE_Vec2LengthSquared(vec));
}

float ROSE_Vec2Distance(const ROSE_Vec2 vec_a, const ROSE_Vec2 vec_b)
{
	return ROSE_Vec2Length(ROSE_Vec2Sub(vec_a, vec_b));
}

ROSE_Vec3 ROSE_Vec3Add(const ROSE_Vec3 vec_a, const ROSE_Vec3 vec_b)
{
	return (ROSE_Vec3) {
		.x = vec_a.x + vec_b.x,
		.y = vec_a.y + vec_b.y,
		.z = vec_a.z + vec_b.z,
	};
}

ROSE_Vec3 ROSE_Vec3Sub(const ROSE_Vec3 vec_a, const ROSE_Vec3 vec_b)
{
	return (ROSE_Vec3) {
		.x = vec_a.x - vec_b.x,
		.y = vec_a.y - vec_b.y,
		.z = vec_a.z - vec_b.z,
	};
}

ROSE_Vec3 ROSE_Vec3Scale(const ROSE_Vec3 vec, const float scale)
{
	return (ROSE_Vec3) {
		.x = vec.x * scale,
		.y = vec.y * scale,
		.z = vec.z * scale,
	};
}

ROSE_Vec3 ROSE_Vec3Lerp(const ROSE_Vec3 begin, const ROSE_Vec3 end, const float t)
{
	return ROSE_Vec3Add(begin, ROSE_Vec3Scale(ROSE_Vec3Sub(end, begin), t));
}

float ROSE_Vec3Dot(const ROSE_Vec3 vec_a, const ROSE_Vec3 vec_b)
{
	return
		(vec_a.x * vec_b.x) +
		(vec_a.y * vec_b.y) +
		(vec_a.z * vec_b.z);
}

ROSE_Vec3 ROSE_Vec3Cross(const ROSE_Vec3 vec_a, const ROSE_Vec3 vec_b)
{
	return (ROSE_Vec3) {
		.x = (vec_a.y * vec_b.z) - (vec_a.z * vec_b.y),
		.y = (vec_a.z * vec_b.x) - (vec_a.x * vec_b.z),
		.z = (vec_a.x * vec_b.y) - (vec_a.y * vec_b.x),
	};
}

ROSE_Vec3 ROSE_Vec3Normalize(const ROSE_Vec3 vec)
{
	const float length = ROSE_Vec3Length(vec);
	
	if (length < ROSE_EPSILON) {
		return ROSE_VEC3_ZERO;
	}
	
	return ROSE_Vec3Scale(vec, 1.0f / length);
}

float ROSE_Vec3LengthSquared(const ROSE_Vec3 vec)
{
	return ROSE_Vec3Dot(vec, vec);
}

float ROSE_Vec3Length(const ROSE_Vec3 vec)
{
	return sqrtf(ROSE_Vec3LengthSquared(vec));
}

float ROSE_Vec3Distance(const ROSE_Vec3 vec_a, const ROSE_Vec3 vec_b)
{
	return ROSE_Vec3Length(ROSE_Vec3Sub(vec_a, vec_b));
}

float ROSE_QuatDot(const ROSE_Quat quat_a, const ROSE_Quat quat_b)
{
	return
		(quat_a.w * quat_b.w) +
		(quat_a.x * quat_b.x) +
		(quat_a.y * quat_b.y) +
		(quat_a.z * quat_b.z);
}

ROSE_Quat ROSE_QuatNegate(const ROSE_Quat quat)
{
	return (ROSE_Quat) {
		.w = -quat.w,
		.x = -quat.x,
		.y = -quat.y,
		.z = -quat.z,
	};
}

ROSE_Quat ROSE_QuatConjugate(const ROSE_Quat quat)
{
	return (ROSE_Quat) {
		.w =  quat.w,
		.x = -quat.x,
		.y = -quat.y,
		.z = -quat.z,
	};
}

ROSE_Quat ROSE_QuatMult(const ROSE_Quat quat_a, const ROSE_Quat quat_b)
{
	return (ROSE_Quat) {
		.w = (quat_a.w * quat_b.w) - (quat_a.x * quat_b.x) - (quat_a.y * quat_b.y) - (quat_a.z * quat_b.z),
		.x = (quat_a.w * quat_b.x) + (quat_a.x * quat_b.w) + (quat_a.y * quat_b.z) - (quat_a.z * quat_b.y),
		.y = (quat_a.w * quat_b.y) - (quat_a.x * quat_b.z) + (quat_a.y * quat_b.w) + (quat_a.z * quat_b.x),
		.z = (quat_a.w * quat_b.z) + (quat_a.x * quat_b.y) - (quat_a.y * quat_b.x) + (quat_a.z * quat_b.w),
	};
}

ROSE_Quat ROSE_QuatSLerp(const ROSE_Quat begin, ROSE_Quat end, const float t)
{
	float dot = ROSE_QuatDot(begin, end);
	
	if (dot < 0.0f) {
		end = ROSE_QuatNegate(end);
		dot = -dot;
	}
	
	if (dot > 0.9995f) {
		const ROSE_Quat result = {
			.w = ROSE_Lerp(begin.w, end.w, t),
			.x = ROSE_Lerp(begin.x, end.x, t),
			.y = ROSE_Lerp(begin.y, end.y, t),
			.z = ROSE_Lerp(begin.z, end.z, t),
		};
		
		return ROSE_QuatNormalize(result);
	}
	
	const float theta = acosf(dot);
	const float sine = sinf(theta);
	const float wa = sinf((1.0f - t) * theta) / sine;
	const float wb = sinf(t * theta) / sine;
	
	return (ROSE_Quat) {
		.w = (begin.w * wa) + (end.w * wb),
		.x = (begin.x * wa) + (end.x * wb),
		.y = (begin.y * wa) + (end.y * wb),
		.z = (begin.z * wa) + (end.z * wb),
	};
}

ROSE_Quat ROSE_QuatNormalize(const ROSE_Quat quat)
{
	const float length = sqrtf(ROSE_QuatDot(quat, quat));
	
	if (length < ROSE_EPSILON) {
		return ROSE_QUAT_IDENTITY;
	}
	
	const float inverse = 1.0f / length;
	
	return (ROSE_Quat) {
		.w = quat.w * inverse,
		.x = quat.x * inverse,
		.y = quat.y * inverse,
		.z = quat.z * inverse,
	};
}

ROSE_Vec3 ROSE_QuatRotateVector(const ROSE_Quat quat, const ROSE_Vec3 vec)
{
	const ROSE_Vec3 u = { .x = quat.x, .y = quat.y, .z = quat.z };
	const ROSE_Vec3 t = ROSE_Vec3Scale(ROSE_Vec3Cross(u, vec), 2.0f);
	return ROSE_Vec3Add(ROSE_Vec3Add(vec, ROSE_Vec3Scale(t, quat.w)), ROSE_Vec3Cross(u, t));
}

ROSE_Quat ROSE_QuatRotate(const ROSE_Quat quat, const ROSE_Vec3 axis, const float degrees)
{
	const ROSE_Vec3 a = ROSE_Vec3Normalize(axis);
	
	if (ROSE_Vec3LengthSquared(a) == 0.0f) {
		return quat;
	}
	
	const float half = degrees * ROSE_DEG_TO_RAD * 0.5f;
	const float sine = sinf(half);
	
	const ROSE_Quat rotation = {
		.w = cosf(half),
		.x = a.x * sine,
		.y = a.y * sine,
		.z = a.z * sine,
	};
	
	return ROSE_QuatNormalize(ROSE_QuatMult(rotation, quat));
}

ROSE_Vec3 ROSE_QuatForward(const ROSE_Quat quat)
{
	return ROSE_QuatRotateVector(quat, ROSE_VEC3_ZPOS);
}

ROSE_Vec3 ROSE_QuatRight(const ROSE_Quat quat)
{
	return ROSE_QuatRotateVector(quat, ROSE_VEC3_XPOS);
}

ROSE_Vec3 ROSE_QuatUp(const ROSE_Quat quat)
{
	return ROSE_QuatRotateVector(quat, ROSE_VEC3_YPOS);
}

ROSE_Matrix ROSE_MatrixMult(const ROSE_Matrix a, const ROSE_Matrix b)
{
	ROSE_Matrix result = {};
	
	for (int row = 0; row < 4; row++) {
		for (int col = 0; col < 4; col++) {
			float sum = 0.0f;
			
			for (int k = 0; k < 4; k++) {
				sum += a.m[row * 4 + k] * b.m[k * 4 + col];
			}
			
			result.m[row * 4 + col] = sum;
		}
	}
	
	return result;
}

ROSE_Matrix ROSE_MatrixModel(const ROSE_Vec3 position, const ROSE_Quat orientation, const float scale)
{
	const ROSE_Vec3 r = ROSE_Vec3Scale(ROSE_QuatRight(orientation), scale);
	const ROSE_Vec3 u = ROSE_Vec3Scale(ROSE_QuatUp(orientation), scale);
	const ROSE_Vec3 f = ROSE_Vec3Scale(ROSE_QuatForward(orientation), scale);
	const ROSE_Vec3 p = position;
	
	return (ROSE_Matrix) {{
		r.x, r.y, r.z, 0.0f,
		u.x, u.y, u.z, 0.0f,
		f.x, f.y, f.z, 0.0f,
		p.x, p.y, p.z, 1.0f,
	}};
}

ROSE_Matrix ROSE_MatrixView(const ROSE_Vec3 position, const ROSE_Quat orientation)
{
	const ROSE_Vec3 r = ROSE_QuatRight(orientation);
	const ROSE_Vec3 u = ROSE_QuatUp(orientation);
	const ROSE_Vec3 f = ROSE_QuatForward(orientation);
	const ROSE_Vec3 p = position;
	
	const float d0 = -ROSE_Vec3Dot(p, r);
	const float d1 = -ROSE_Vec3Dot(p, u);
	const float d2 = -ROSE_Vec3Dot(p, f);
	
	return (ROSE_Matrix) {{
		r.x, u.x, f.x, 0.0f,
		r.y, u.y, f.y, 0.0f,
		r.z, u.z, f.z, 0.0f,
		d0, d1, d2, 1.0f,
	}};
}

ROSE_Matrix ROSE_MatrixProject(const float fov_degrees, const float aspect, const float near_plane, const float far_plane)
{
	const float ys = 1.0f / tanf(fov_degrees * ROSE_DEG_TO_RAD * 0.5f);
	const float xs = ys / aspect;
	const float zs = far_plane / (far_plane - near_plane);
	const float np = -near_plane * zs;
	
	return (ROSE_Matrix) {{
		xs, 0.0f, 0.0f, 0.0f,
		0.0f, ys, 0.0f, 0.0f,
		0.0f, 0.0f, zs, 1.0f,
		0.0f, 0.0f, np, 0.0f,
	}};
}

ROSE_Matrix ROSE_MatrixMVP(const ROSE_Matrix model, const ROSE_Matrix view, const ROSE_Matrix project)
{
	return ROSE_MatrixMult(ROSE_MatrixMult(model, view), project);
}

