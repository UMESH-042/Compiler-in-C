#include <iostream>
#include <vector>

template<typename T>
class Total {
public:
    T operator()(const std::vector<T>& values) const {
        T sum{};
        for (const auto& value : values) sum += value;
        return sum;
    }
};

int main() {
    const std::vector<int> values{10, 20, 12};
    std::cout << Total<int>{}(values) << '\n';
}
