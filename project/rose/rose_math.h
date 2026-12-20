
/*
 *   Header [rose_math.h]
 */

#ifndef ROSE_MATH_HEADER_GUARD
#define ROSE_MATH_HEADER_GUARD

typedef struct ROSE_Vec2 {
	float x, y;
} ROSE_Vec2;

typedef struct ROSE_Vec3 {
	float x, y, z;
} ROSE_Vec3;

typedef struct ROSE_Quat {
	float w, x, y, z;
} ROSE_Quat;

typedef struct ROSE_Matrix {
	float m[16];
} ROSE_Matrix;

constexpr static ROSE_Vec2 ROSE_VEC2_ZERO = { .x =  0.0f, .y =  0.0f };
constexpr static ROSE_Vec2 ROSE_VEC2_XPOS = { .x =  1.0f, .y =  0.0f };
constexpr static ROSE_Vec2 ROSE_VEC2_XNEG = { .x = -1.0f, .y =  0.0f };
constexpr static ROSE_Vec2 ROSE_VEC2_YPOS = { .x =  0.0f, .y =  1.0f };
constexpr static ROSE_Vec2 ROSE_VEC2_YNEG = { .x =  0.0f, .y = -1.0f };

constexpr static ROSE_Vec3 ROSE_VEC3_ZERO = { .x =  0.0f, .y =  0.0f, .z =  0.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_XPOS = { .x =  1.0f, .y =  0.0f, .z =  0.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_XNEG = { .x = -1.0f, .y =  0.0f, .z =  0.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_YPOS = { .x =  0.0f, .y =  1.0f, .z =  0.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_YNEG = { .x =  0.0f, .y = -1.0f, .z =  0.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_ZPOS = { .x =  0.0f, .y =  0.0f, .z =  1.0f };
constexpr static ROSE_Vec3 ROSE_VEC3_ZNEG = { .x =  0.0f, .y =  0.0f, .z = -1.0f };

constexpr static ROSE_Quat ROSE_QUAT_IDENTITY = {
	.w = 1.0f,
	.x = 0.0f,
	.y = 0.0f,
	.z = 0.0f,
};

constexpr static ROSE_Matrix ROSE_MATRIX_IDENTITY = {{
	1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 1.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.0f,
}};

[[nodiscard]] float       ROSE_Clamp(float value, float min, float max);
[[nodiscard]] float       ROSE_Lerp(float begin, float end, float t);

[[nodiscard]] ROSE_Vec2   ROSE_Vec2Add(ROSE_Vec2 vec_a, ROSE_Vec2 vec_b);
[[nodiscard]] ROSE_Vec2   ROSE_Vec2Sub(ROSE_Vec2 vec_a, ROSE_Vec2 vec_b);
[[nodiscard]] ROSE_Vec2   ROSE_Vec2Scale(ROSE_Vec2 vec, float scale);
[[nodiscard]] ROSE_Vec2   ROSE_Vec2Lerp(ROSE_Vec2 begin, ROSE_Vec2 end, float t);
[[nodiscard]] float       ROSE_Vec2Dot(ROSE_Vec2 vec_a, ROSE_Vec2 vec_b);
[[nodiscard]] float       ROSE_Vec2Cross(ROSE_Vec2 vec_a, ROSE_Vec2 vec_b);
[[nodiscard]] ROSE_Vec2   ROSE_Vec2Normalize(ROSE_Vec2 vec);
[[nodiscard]] float       ROSE_Vec2LengthSquared(ROSE_Vec2 vec);
[[nodiscard]] float       ROSE_Vec2Length(ROSE_Vec2 vec);
[[nodiscard]] float       ROSE_Vec2Distance(ROSE_Vec2 vec_a, ROSE_Vec2 vec_b);

[[nodiscard]] ROSE_Vec3   ROSE_Vec3Add(ROSE_Vec3 vec_a, ROSE_Vec3 vec_b);
[[nodiscard]] ROSE_Vec3   ROSE_Vec3Sub(ROSE_Vec3 vec_a, ROSE_Vec3 vec_b);
[[nodiscard]] ROSE_Vec3   ROSE_Vec3Scale(ROSE_Vec3 vec, float scale);
[[nodiscard]] ROSE_Vec3   ROSE_Vec3Lerp(ROSE_Vec3 begin, ROSE_Vec3 end, float t);
[[nodiscard]] float       ROSE_Vec3Dot(ROSE_Vec3 vec_a, ROSE_Vec3 vec_b);
[[nodiscard]] ROSE_Vec3   ROSE_Vec3Cross(ROSE_Vec3 vec_a, ROSE_Vec3 vec_b);
[[nodiscard]] ROSE_Vec3   ROSE_Vec3Normalize(ROSE_Vec3 vec);
[[nodiscard]] float       ROSE_Vec3LengthSquared(ROSE_Vec3 vec);
[[nodiscard]] float       ROSE_Vec3Length(ROSE_Vec3 vec);
[[nodiscard]] float       ROSE_Vec3Distance(ROSE_Vec3 vec_a, ROSE_Vec3 vec_b);

[[nodiscard]] float       ROSE_QuatDot(ROSE_Quat quat_a, ROSE_Quat quat_b);
[[nodiscard]] ROSE_Quat   ROSE_QuatNegate(ROSE_Quat quat);
[[nodiscard]] ROSE_Quat   ROSE_QuatConjugate(ROSE_Quat quat);
[[nodiscard]] ROSE_Quat   ROSE_QuatMult(ROSE_Quat quat_a, ROSE_Quat quat_b);
[[nodiscard]] ROSE_Quat   ROSE_QuatSLerp(ROSE_Quat begin, ROSE_Quat end, float t);
[[nodiscard]] ROSE_Quat   ROSE_QuatNormalize(ROSE_Quat quat);
[[nodiscard]] ROSE_Vec3   ROSE_QuatRotateVector(ROSE_Quat quat, ROSE_Vec3 vec);
[[nodiscard]] ROSE_Quat   ROSE_QuatRotate(ROSE_Quat quat, ROSE_Vec3 axis, float degrees);
[[nodiscard]] ROSE_Vec3   ROSE_QuatForward(ROSE_Quat quat);
[[nodiscard]] ROSE_Vec3   ROSE_QuatRight(ROSE_Quat quat);
[[nodiscard]] ROSE_Vec3   ROSE_QuatUp(ROSE_Quat quat);

[[nodiscard]] ROSE_Matrix ROSE_MatrixMult(ROSE_Matrix a, ROSE_Matrix b);
[[nodiscard]] ROSE_Matrix ROSE_MatrixModel(ROSE_Vec3 position, ROSE_Quat orientation, float scale);
[[nodiscard]] ROSE_Matrix ROSE_MatrixView(ROSE_Vec3 position, ROSE_Quat orientation);
[[nodiscard]] ROSE_Matrix ROSE_MatrixProject(float fov_degrees, float aspect, float near_plane, float far_plane);
[[nodiscard]] ROSE_Matrix ROSE_MatrixMVP(ROSE_Matrix model, ROSE_Matrix view, ROSE_Matrix project);

#endif /* ROSE_MATH_HEADER_GUARD */

