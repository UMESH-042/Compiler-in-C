#!/bin/sh
set -eu
dir=$(mktemp -d build/native.XXXXXX)
trap 'rm -rf "$dir"' EXIT
compile() {
    PATH=/nonexistent CXX=/nonexistent ./build/cppcompiler "$@"
}
cat > "$dir/lib.cc" <<'CPP'
int fact(int n) {
    if (n <= 1) return 1;
    return n * fact(n - 1);
}
int sub(int x, int y) { return x - y; }
CPP
cat > "$dir/main.cpp" <<'CPP'
#include <iostream>
#define N (2 + 3)
int fact(int);
int sub(int, int);
void show(const int x) { std::cout << x << ' '; }
int main() {
    const auto limit = N;
    int sum = 0;
    for (int i = 0; i < limit; ++i) {
        if (i == 2) continue;
        sum += i;
    }
    while (true) {
        if (sum == 10) break;
        sum++;
    }
    false && ++sum;
    true || ++sum;
    show(sum);
    { int sum = -7; show(sum / 3); show(sum % 3); }
    show(sub(fact(limit), sum));
    show(-2147483647 - 1);
    char c = 65;
    bool b = 9;
    std::cout << c << b << (sum << 2) << std::endl;
    return 23;
}
CPP
compile "$dir/main.cpp" "$dir/lib.cc" -o "$dir/with spaces"
status=0
"$dir/with spaces" > "$dir/out" || status=$?
test "$status" = 23
printf '%s\n' '10 -2 -1 110 -2147483648 A140' | cmp - "$dir/out"
echo 'int main(){ return 2+5*8; }' > "$dir/fold.cpp"
compile "$dir/fold.cpp" --ir | grep -q '^const 42$'
echo preserve > "$dir/old"
reject() {
    echo "$1" > "$dir/bad.cpp"
    if compile "$dir/bad.cpp" -o "$dir/old" 2>"$dir/error"; then
        echo "unexpected success for $1" >&2
        exit 1
    fi
    grep -q "$2" "$dir/error"
    test "$(cat "$dir/old")" = preserve
}
reject 'int main(){ return x; }' 'unknown variable'
reject 'int main(){ int a; int a; }' 'redeclaration'
reject 'int main(){ const int x=1; ++x; }' 'const'
reject 'int main(){ break; }' 'outside loop'
reject 'int f(int x){return x;} int main(){return f();}' 'argument count'
reject 'int main(){ return; }' 'return type'
reject 'int f(){return 0;}' 'missing int main'
reject 'int main(){double x=1.5;}' 'expected int'
reject 'int main(){return foo();}' 'unresolved'
reject 'int main(){ if(true){ int x=1; } return x; }' 'unknown variable'
reject 'int main(){} int main(){}' 'duplicate'
reject '#include <vector>' 'only built-in'
if compile tests/containers.cpp -o "$dir/invalid" 2>/dev/null; then exit 1; fi
echo 'Native checks passed'

compile --target windows tests/hello.cpp -o "$dir/hello.exe"
objdump -p "$dir/hello.exe" > "$dir/imports"
for symbol in pei-x86-64 KERNEL32.dll GetStdHandle WriteFile ExitProcess; do
    grep -Fq "$symbol" "$dir/imports"
done
if compile --target unsupported tests/hello.cpp -o "$dir/bad"; then exit 1; fi
echo 'PE cross-compilation checks passed'
