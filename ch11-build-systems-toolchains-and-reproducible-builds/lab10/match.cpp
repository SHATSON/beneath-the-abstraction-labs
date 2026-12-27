// match.cpp - the one file that pays for <regex>
#include "match.hpp"
#include <map>
#include <regex>
int count_matches(const std::string &pattern, const std::string &s)
{
    const std::regex re(pattern);
    std::map<std::string, int> counts;
    for (auto it = std::sregex_iterator(s.begin(), s.end(), re); it != std::sregex_iterator(); ++it)
        counts[it->str()]++;
    return (int)counts.size();
}
