// Minimal test harness (no external dependencies, no exceptions).
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace gtest_lite
{
struct Case
{
	const char* Name;
	std::function<void()> Fn;
};
inline std::vector<Case>& Registry()
{
	static std::vector<Case> R;
	return R;
}
inline int& Failures()
{
	static int F = 0;
	return F;
}
inline int& Checks()
{
	static int C = 0;
	return C;
}
struct Registrar
{
	Registrar(const char* Name, std::function<void()> Fn) { Registry().push_back({Name, std::move(Fn)}); }
};
} // namespace gtest_lite

#define TEST_CASE(Name)                                                                     \
	static void Name();                                                                     \
	static gtest_lite::Registrar Name##_registrar(#Name, &Name);                             \
	static void Name()

#define EXPECT_TRUE(Cond)                                                                   \
	do                                                                                      \
	{                                                                                       \
		++gtest_lite::Checks();                                                             \
		if (!(Cond))                                                                        \
		{                                                                                   \
			++gtest_lite::Failures();                                                       \
			std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #Cond);                 \
		}                                                                                   \
	} while (0)

#define EXPECT_NEAR(A, B, Tol)                                                              \
	do                                                                                      \
	{                                                                                       \
		++gtest_lite::Checks();                                                             \
		const double ValA_ = (A), ValB_ = (B);                                              \
		if (!(std::fabs(ValA_ - ValB_) <= (Tol)))                                           \
		{                                                                                   \
			++gtest_lite::Failures();                                                       \
			std::printf("    FAIL %s:%d: %s = %.4f, expected %.4f +- %.4f\n", __FILE__, __LINE__, #A, ValA_, ValB_, double(Tol)); \
		}                                                                                   \
	} while (0)

#define EXPECT_EQ_STR(A, B)                                                                 \
	do                                                                                      \
	{                                                                                       \
		++gtest_lite::Checks();                                                             \
		const std::string StrA_ = (A), StrB_ = (B);                                         \
		if (StrA_ != StrB_)                                                                 \
		{                                                                                   \
			++gtest_lite::Failures();                                                       \
			std::printf("    FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, StrA_.c_str(), StrB_.c_str()); \
		}                                                                                   \
	} while (0)
