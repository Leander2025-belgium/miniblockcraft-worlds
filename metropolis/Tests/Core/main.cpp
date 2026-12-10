#include "TestFramework.h"

int main()
{
	int FailedCases = 0;
	for (const auto& C : gtest_lite::Registry())
	{
		const int Before = gtest_lite::Failures();
		C.Fn();
		const bool bOk = gtest_lite::Failures() == Before;
		FailedCases += bOk ? 0 : 1;
		std::printf("[%s] %s\n", bOk ? " OK " : "FAIL", C.Name);
	}
	std::printf("\n%zu test cases, %d checks, %d failed checks, %d failed cases\n", gtest_lite::Registry().size(), gtest_lite::Checks(),
		gtest_lite::Failures(), FailedCases);
	return FailedCases == 0 ? 0 : 1;
}
