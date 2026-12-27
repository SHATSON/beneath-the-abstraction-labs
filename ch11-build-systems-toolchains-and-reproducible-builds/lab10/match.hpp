// match.hpp - the only interface the other files see: no <regex> here
#pragma once
#include <string>
int count_matches(const std::string &pattern, const std::string &s);
