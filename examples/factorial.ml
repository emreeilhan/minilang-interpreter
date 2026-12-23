// Factorial calculator: variables, multiplication and a while loop.
let n = 10;
let result = 1;
let factor = 2;

while (factor <= n) {
    result = result * factor;
    factor = factor + 1;
}

print("Factorial of", n, "is", result);
