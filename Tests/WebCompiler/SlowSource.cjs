// Takes clang far longer than any test waits. clang limits the steps of one constant, but
// not the number of constants.
const slowSource = `
#include <utility>

template <int seed>
constexpr int count()
{
    auto result = seed;

    for (auto index = 0; index < 200'000; ++index)
        result ^= index;

    return result;
}

template <int seed>
constexpr int value = count<seed>();

template <int... seeds>
int getFirst(std::integer_sequence<int, seeds...>)
{
    constexpr int values[] = {value<seeds>...};
    return values[0];
}

int main() { return getFirst(std::make_integer_sequence<int, 10'000> {}); }
`;

module.exports = {slowSource};
