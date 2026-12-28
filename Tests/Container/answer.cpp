#include <stdexcept>
#include <string>
#include <vector>

namespace
{
int parse(const std::string& text)
{
    try
    {
        return std::stoi(text);
    }
    catch (const std::invalid_argument&)
    {
        return 2;
    }
}
} // namespace

extern "C" int answer()
{
    auto sum = 0;

    for (const auto& text: std::vector<std::string> {"30", "10", "not a number"})
        sum += parse(text);

    return sum;
}
