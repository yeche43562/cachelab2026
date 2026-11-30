/*
请注意，你的代码不能出现任何 int/short/char/float/double/auto 等局部变量/函数传参，我们仅允许使用 reg 定义的寄存器变量。
其中 reg 等价于一个 int。

你不能自己申请额外的内存，即不能使用 new/malloc，作为补偿我们传入了一段 buffer，大小为 BUFFER_SIZE = 64，你可以视情况使用。

我们的数组按照 A, B, C, buffer 的顺序在内存上连续紧密排列，且 &A = 0x30000000（这是模拟的设定，不是 A 的真实地址）

如果你需要以更自由的方式访问内存，你可以以相对 A 的方式访问，比如 A[100]，用 *(0x30000000) 是无法访问到的。

如果你有定义常量的需求（更严谨的说法是，你想定义的是汇编层面的立即数，不应该占用寄存器），请参考下面这种方式使用宏定义来完成。
*/

#include "cachelab.h"

#define m case0_m
#define n case0_n
#define p case0_p

// 我们用这个 2*2*2 的矩阵乘法来演示寄存器是怎么被分配的
void gemm_case0(ptr_reg A, ptr_reg B, ptr_reg C, ptr_reg buffer)
{ // allocate 0 1 2 3
  for (reg i = 0; i < m; ++i)
  { // allocate 4
    for (reg j = 0; j < p; ++j)
    {               // allocate 5
      reg tmpc = 0; // allocate 6
      for (reg k = 0; k < n; ++k)
      {                          // allocate 7
        reg tmpa = A[i * n + k]; // allocate 8
        reg tmpb = B[k * p + j]; // allocate 9
        tmpc += tmpa * tmpb;
      } // free 9 8
      // free 7
      C[i * p + j] = tmpc;
    } // free 6
    // free 5
  }
  // free 4
} // free 3 2 1 0

#undef m
#undef n
#undef p

// Accumulate a rows-by-four output tile through the full inner dimension.
// Flatten the tile coordinates to keep one additional register for arithmetic.
struct Case1 { enum { rows = 6, m = case1_m, n = case1_n, p = case1_p }; };
struct Case2 { enum { rows = 4, m = case2_m, n = case2_n, p = case2_p }; };
struct Case3 { enum { rows = 6, m = case3_m, n = case3_n, p = case3_p }; };

template <class Shape>
static void multiply(ptr_reg &A, ptr_reg &B, ptr_reg &C)
{
  enum { Rows = Shape::rows, M = Shape::m, N = Shape::n, P = Shape::p, column_tiles = (P + 3) / 4 };
  for (reg tile = 0; tile < ((M + Rows - 1) / Rows) * column_tiles; ++tile) {
    reg sums[Rows][4];
    for (reg k = 0; k < N; ++k) {
      reg right[4];
      for (reg c = 0; c < 4 && (tile % column_tiles) * 4 + c < P; ++c)
        right[c] = B[k * P + (tile % column_tiles) * 4 + c];

      for (reg r = 0; r < Rows && (tile / column_tiles) * Rows + r < M; ++r) {
        reg left = A[((tile / column_tiles) * Rows + r) * N + k];
        sums[r][0] += left * right[0];
        sums[r][1] += left * right[1];
        sums[r][2] += left * right[2];
        sums[r][3] += left * right[3];
      }
    }
    for (reg r = 0; r < Rows && (tile / column_tiles) * Rows + r < M; ++r)
      for (reg c = 0; c < 4 && (tile % column_tiles) * 4 + c < P; ++c)
        C[((tile / column_tiles) * Rows + r) * P + (tile % column_tiles) * 4 + c] = sums[r][c];
  }
}

void gemm_case1(ptr_reg A, ptr_reg B, ptr_reg C, ptr_reg buffer)
{
  multiply<Case1>(A, B, C);
}

void gemm_case2(ptr_reg A, ptr_reg B, ptr_reg C, ptr_reg buffer)
{
  multiply<Case2>(A, B, C);
}

void gemm_case3(ptr_reg A, ptr_reg B, ptr_reg C, ptr_reg buffer)
{
  multiply<Case3>(A, B, C);
}
