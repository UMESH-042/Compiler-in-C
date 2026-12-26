#include <iostream>

int factorial(int n) {
    if (n < 2) return 1;
    return n * factorial(n - 1);
}

int main() {
    int x = -7;
    std::cout << factorial(5) << ' ' << x << " A" << true << '\n';
    return 23;
}
