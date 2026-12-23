// Short-circuit demonstration: logical operators avoid an invalid calculation.
let x = 0;

if (x != 0 && 10 / x > 2) {
    print("Condition satisfied");
} else {
    print("Division avoided by &&");
}

if (x == 0 || 10 / x > 2) {
    print("Division avoided by ||");
}

x = 4;
if (x != 0 && 10 / x > 2) {
    print("Division evaluated:", 10 / x);
}
