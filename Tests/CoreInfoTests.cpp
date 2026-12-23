#include "CoreInfo.h"
#include "TestFramework.h"

TEST(CoreVersionIsNotEmpty)
{
    CHECK(cr::CoreVersion() != nullptr);
    CHECK(cr::CoreVersion()[0] != '\0');
}
