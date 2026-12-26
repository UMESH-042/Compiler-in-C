#include <iostream>

int add(int x, int y) {
    return x + y;
}

int main() {
    auto answer = add(20, 22);
    bool show = true;
    if (show) std::cout << "Answer: " << answer << '\n';
    return 0;
}
