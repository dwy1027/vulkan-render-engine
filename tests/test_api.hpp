#pragma once

#include <cmath>
#include <cstdio>
#include <string>

inline int g_fails = 0;
inline int g_checks = 0;

#define CHECK(cond)                                                                      \
  do {                                                                                   \
    ++g_checks;                                                                          \
    if (!(cond)) {                                                                       \
      std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      ++g_fails;                                                                         \
    }                                                                                    \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                                            \
  do {                                                                                   \
    ++g_checks;                                                                          \
    double _d = std::fabs(double(a) - double(b));                                        \
    if (_d > (eps)) {                                                                    \
      std::fprintf(stderr, "CHECK_NEAR failed %s:%d: %g vs %g (eps %g)\n", __FILE__,      \
                   __LINE__, double(a), double(b), double(eps));                         \
      ++g_fails;                                                                         \
    }                                                                                    \
  } while (0)

void test_brdf();
void test_frustum();
void test_tonemap();
void test_csm();
void test_scene_graph();
void test_hiz();
void test_image();
void test_render_graph();
