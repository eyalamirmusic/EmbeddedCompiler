#pragma once

#include <eacp/Core/Maths/Vec.h>

// What one file defines and another uses cannot be in an unnamed namespace. It has a
// namespace of its own instead, so that no name is also one of the app's. Everything
// else stays in the unnamed namespace of its file.
namespace Sample
{
constexpr auto petals = 7.f;

// Changes slowly with the time, in seconds.
eacp::Maths::Vec3 getColour(float time);
} // namespace Sample
