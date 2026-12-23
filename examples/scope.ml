// Scope demonstration: shadowing, outer assignment and local variables.
let x = 10;
let total = 0;

{
    let x = x + 1; // the initializer still reads the outer x
    print("inner x:", x);
    total = total + x; // no declaration here, so this updates the outer total
    {
        x = x * 2; // updates the nearest x
        print("nearest x updated:", x);
    }
}

print("outer x:", x);
print("total:", total);

let i = 0;
while (i < 2) {
    let square = i * i; // removed after each iteration
    print("square:", square);
    i = i + 1;
}
