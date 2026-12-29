#pragma once
// The test drives and what belongs to them are only in a build with -DGPS_TEST, never in the version for everybody
#ifdef GPS_TEST
constexpr bool kTestBuild = true;
#else
constexpr bool kTestBuild = false;
#endif
