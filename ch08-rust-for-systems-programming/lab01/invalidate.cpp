// invalidate.cpp - the same bug in C++. It compiles cleanly and usually "works".
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v = {1, 2, 3};
    const int &first = v[0];
    v.push_back(4);                       // reallocates: 'first' now refers to freed memory
    std::printf("first = %d\n", first);
}
