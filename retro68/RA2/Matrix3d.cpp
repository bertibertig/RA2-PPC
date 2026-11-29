// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The matrix and fast-math functions of game.exe 1.006 the voxel library
// needs (Matrix3d.h). Each follows the exe's x87 order of operations:
// products of two floats are exact in double, sums are rounded to double
// (53-bit precision, as the exe's control word 0x027F), and results are
// rounded to float where the exe stores a float.

#include "Matrix3d.h"

#include <math.h>
#include <string.h>

namespace {

// 0x00801DC4: sin(i * 2pi / 8192) for i = 0..0x27FF (0x800 entries past
// a full turn for the cosine). 0x00817DFC: the mantissas of the square
// roots of [1, 2) (index bit 13 clear) and [2, 4) (set), 8192 steps each.
float SinTable[0x2800];
unsigned long SqrtTable[0x4000];
bool FastMathReady = false;

inline unsigned long Float_Bits(float value)
{
    unsigned long bits;
    memcpy(&bits, &value, 4);
    return bits;
}

inline float Bits_Float(unsigned long bits)
{
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

inline void Double_Bits(double value, unsigned long &high, unsigned long &low)
{
    unsigned char raw[8];
    memcpy(raw, &value, 8);
    // Native order; the test below finds the high word.
    union { double d; unsigned long w[2]; } probe;
    probe.d = 1.0;
    bool high_first = probe.w[0] != 0;
    unsigned long w0, w1;
    memcpy(&w0, raw, 4);
    memcpy(&w1, raw + 4, 4);
    high = high_first ? w0 : w1;
    low = high_first ? w1 : w0;
}

// A double rounded toward zero to float (normal numbers only; the tables
// have no others but zero).
float Truncate_To_Float(double value)
{
    if (value == 0.0)
        return 0.0f;
    unsigned long high, low;
    Double_Bits(value, high, low);
    unsigned long sign = high & 0x80000000UL;
    int exponent = (int)((high >> 20) & 0x7FF) - 1023 + 127;
    unsigned long mantissa = ((high & 0xFFFFFUL) << 3) | (low >> 29);
    return Bits_Float(sign | ((unsigned long)exponent << 23) | mantissa);
}

// __ftol (0x0077F110): truncation toward zero; the low 32 bits of the
// 64-bit result.
inline long Ftol(double value)
{
    return (long)(long long)value;
}

}  // namespace

void Init_Fast_Math(void)
{
    if (FastMathReady)
        return;
    // The table holds the double sine of i * (2pi / 8192) truncated to
    // float, except at pi and 2pi, where it holds the x87's fsin results
    // (fsin reduces with its own 66-bit pi): checked against all entries
    // of the user's game.exe (docs/findings.md "Voxels").
    for (int i = 0; i < 0x2800; i++)
        SinTable[i] = Truncate_To_Float(sin(i * 0.0007669903939428206));
    SinTable[0x1000] = Bits_Float(0x250D3000UL);
    SinTable[0x2000] = Bits_Float(0xA58D3000UL);
    // The square-root mantissas: the double root truncated to 23 bits.
    for (int i = 0; i < 0x4000; i++) {
        double x = 1.0 + (i & 0x1FFF) / 8192.0;
        if (i & 0x2000)
            x *= 2.0;
        unsigned long high, low;
        Double_Bits(sqrt(x), high, low);
        SqrtTable[i] = (((high & 0xFFFFFUL) << 3) | (low >> 29)) & 0x7FFFFFUL;
    }
    FastMathReady = true;
}

// game.exe 0x004BA480
float Fast_Sin(double angle)
{
    long n = Ftol(angle * 2607.594482421875);
    long index = n / 2;
    index %= 0x2000;
    if (index < 0)
        index += 0x2000;
    if ((n & 1) && index < 0x1FFF)
        index++;
    return SinTable[index];
}

// game.exe 0x004BA4D0: the sine table a quarter turn on.
float Fast_Cos(double angle)
{
    long n = Ftol(angle * 2607.594482421875);
    long index = n / 2;
    index %= 0x2000;
    if (index < 0)
        index += 0x2000;
    index += 0x800;
    if ((n & 1) && index < 0x27FF)
        index++;
    return SinTable[index];
}

// game.exe 0x004BA410
float Fast_Sqrt(double value)
{
    if (value == 0.0)
        return 0.0f;
    if (!(value > 0.0))
        value = value * -1.0;
    unsigned long bits = Float_Bits((float)value);
    long exponent = (long)(bits >> 23) - 0x7F;
    unsigned long mantissa = bits & 0x7FFFFFUL;
    if (exponent & 1)
        mantissa |= 0x800000UL;
    short half = (short)exponent;
    half >>= 1;
    unsigned long result = SqrtTable[mantissa >> 10] + ((unsigned long)((long)half + 0x7F) << 23);
    return Bits_Float(result);
}

// game.exe 0x00590060
void Matrix3D::Make_Identity(void)
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            Row[r][c] = (r == c) ? 1.0f : 0.0f;
}

// game.exe 0x00590760
void Matrix3D::Rotate_X(float angle)
{
    double s = Fast_Sin(angle);
    double c = Fast_Cos(angle);
    for (int r = 0; r < 3; r++) {
        double a = Row[r][1], b = Row[r][2];
        Row[r][1] = (float)(a * c + b * s);
        Row[r][2] = (float)(b * c - a * s);
    }
}

// game.exe 0x00590880
void Matrix3D::Rotate_Y(float angle)
{
    double s = Fast_Sin(angle);
    double c = Fast_Cos(angle);
    for (int r = 0; r < 3; r++) {
        double a = Row[r][0], b = Row[r][2];
        Row[r][0] = (float)(a * c - b * s);
        Row[r][2] = (float)(b * c + a * s);
    }
}

// game.exe 0x005909A0
void Matrix3D::Rotate_Z(float angle)
{
    double c = Fast_Cos(angle);
    double s = Fast_Sin(angle);
    for (int r = 0; r < 3; r++) {
        double a = Row[r][0], b = Row[r][1];
        Row[r][0] = (float)(b * s + a * c);
        Row[r][1] = (float)(b * c - a * s);
    }
}

// game.exe 0x0059ED30 (MotLib's scaling, per matrix)
// game.exe 0x00590210
void Matrix3D::Scale(float scale)
{
    for (int c = 0; c < 3; c++)
        for (int r = 0; r < 3; r++)
            Row[r][c] = (float)((double)scale * Row[r][c]);
}

void Matrix3D::Scale_Translation(float scale)
{
    for (int r = 0; r < 3; r++)
        Row[r][3] = (float)((double)scale * Row[r][3]);
}

// game.exe 0x00591180: every element (a[i][2]*b[2][j] + a[i][1]*b[1][j])
// + a[i][0]*b[0][j], the translation plus a[i][3].
void Matrix3D::Multiply(Matrix3D &result, Matrix3D const &a, Matrix3D const &b)
{
    Matrix3D out;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            double sum = (double)a.Row[i][2] * b.Row[2][j] + (double)a.Row[i][1] * b.Row[1][j];
            sum = sum + (double)a.Row[i][0] * b.Row[0][j];
            if (j == 3)
                sum = sum + a.Row[i][3];
            out.Row[i][j] = (float)sum;
        }
    }
    result = out;
}

// game.exe 0x00591380
Vector3 Matrix3D::Transform(Matrix3D const &m, Vector3 const &v)
{
    Vector3 out;
    double x = (double)m.Row[0][2] * v.Z + (double)m.Row[0][1] * v.Y;
    x = x + (double)m.Row[0][0] * v.X;
    out.X = (float)(x + m.Row[0][3]);
    double y = (double)m.Row[1][0] * v.X + (double)m.Row[1][2] * v.Z;
    y = y + (double)m.Row[1][1] * v.Y;
    out.Y = (float)(y + m.Row[1][3]);
    double z = (double)m.Row[2][0] * v.X + (double)m.Row[2][2] * v.Z;
    z = z + (double)m.Row[2][1] * v.Y;
    out.Z = (float)(z + m.Row[2][3]);
    return out;
}

// game.exe 0x00590CD0
Vector3 Matrix3D::Rotate_Vector(Matrix3D const &m, Vector3 const &v)
{
    Vector3 out;
    double x = (double)m.Row[0][1] * v.Y + (double)m.Row[0][2] * v.Z;
    out.X = (float)(x + (double)m.Row[0][0] * v.X);
    double y = (double)m.Row[1][1] * v.Y + (double)m.Row[1][0] * v.X;
    out.Y = (float)(y + (double)m.Row[1][2] * v.Z);
    double z = (double)m.Row[2][1] * v.Y + (double)m.Row[2][0] * v.X;
    out.Z = (float)(z + (double)m.Row[2][2] * v.Z);
    return out;
}

// game.exe 0x00591420
void Matrix3D::Inverse_Orthogonal(Matrix3D &result, Matrix3D const &m)
{
    Matrix3D out;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++)
            out.Row[r][c] = m.Row[c][r];
        double t = (double)m.Row[0][r] * m.Row[0][3] + (double)m.Row[2][r] * m.Row[2][3];
        t = t + (double)m.Row[1][r] * m.Row[1][3];
        out.Row[r][3] = (float)-t;
    }
    result = out;
}
