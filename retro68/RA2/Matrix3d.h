// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The 3x4 matrix and the fast trigonometry of game.exe 1.006 that the
// voxel library uses (YRpp: Matrix3D, Vector3D<float>; Westwood's WW3D
// math). File name inferred: the matrix functions lie at
// 0x0058FDE0..0x00591500, the fast sin/cos/sqrt at 0x004BA410..0x004BA520.
//
// Exactness: the exe computes on the x87 in 53-bit precision (control word
// 0x027F) and rounds to float only where it stores a float. These
// functions follow the exe's order of operations with double
// intermediates and float stores, which gives the same bits as long as
// the compiler neither keeps excess precision (host: SSE2 math) nor fuses
// multiply-adds (PPC: -ffp-contract=off). See docs/findings.md "Voxels".

#ifndef RA2_MATRIX3D_H
#define RA2_MATRIX3D_H

struct Vector3
{
    float X, Y, Z;
};

class Matrix3D
{
public:
    // Row-major 3x4: Row[r][0..2] the rotation, Row[r][3] the translation.
    float Row[3][4];

    // game.exe 0x00590060 (thiscall)
    void Make_Identity(void);
    // game.exe 0x00590760 / 0x00590880 / 0x005909A0 (thiscall, float):
    // this = this * R(angle) with the table sine/cosine.
    void Rotate_X(float angle);
    void Rotate_Y(float angle);
    void Rotate_Z(float angle);
    // game.exe 0x00590210 (thiscall float): the 3x3 part times `scale`.
    void Scale(float scale);
    // game.exe 0x0059ED30's part (port helper): translation *= scale.
    void Scale_Translation(float scale);

    // game.exe 0x00591180 (fastcall result, a; b): a * b.
    static void Multiply(Matrix3D &result, Matrix3D const &a, Matrix3D const &b);
    // game.exe 0x00591380 (fastcall result, m; v): m * (v, 1).
    static Vector3 Transform(Matrix3D const &m, Vector3 const &v);
    // game.exe 0x00590CD0 (thiscall m; result, v): the rotation part only.
    static Vector3 Rotate_Vector(Matrix3D const &m, Vector3 const &v);
    // game.exe 0x00591420 (fastcall result, m): the inverse of an
    // orthonormal matrix (transposed rotation, -R^T t).
    static void Inverse_Orthogonal(Matrix3D &result, Matrix3D const &m);
};

// game.exe 0x004BA480 / 0x004BA4D0 (cdecl double): sine and cosine from
// the 8192-step table (0x00801DC4), rounded to the nearest step.
float Fast_Sin(double angle);
float Fast_Cos(double angle);
// game.exe 0x004BA410 (cdecl double): square root from the 16384-entry
// mantissa table (0x00817DFC); |x| for negative x, 0 for 0.
float Fast_Sqrt(double value);
// Builds the sine and square-root tables (both are computed values, see
// docs/findings.md "Voxels"); called once by Voxel_Init.
void Init_Fast_Math(void);

#endif
