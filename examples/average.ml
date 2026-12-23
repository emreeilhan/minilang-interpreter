// Sum and average of the squares 1, 4, 9, ..., 100: accumulation and division.
let count = 10;
let sum = 0;
let i = 1;

while (i <= count) {
    sum = sum + i * i;
    i = i + 1;
}

print("Sum:", sum);
print("Average:", sum / count);
