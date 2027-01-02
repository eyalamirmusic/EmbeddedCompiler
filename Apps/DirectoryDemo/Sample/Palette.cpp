#include "Shared/Palette.h"

#include <cmath>

namespace
{
constexpr auto speed = 0.6f;

float getChannel(float time, float offset)
{
    return 0.6f + 0.4f * std::sin(time * speed + offset);
}
} // namespace

eacp::Maths::Vec3 Sample::getColour(float time)
{
    return {getChannel(time, 0.f), getChannel(time, 2.f), getChannel(time, 4.f)};
}
