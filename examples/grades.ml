// Grade classifier: comparisons and nested conditionals.
let mark = 95;

while (mark >= 35) {
    if (mark >= 90) {
        print(mark, "A");
    } else {
        if (mark >= 75) {
            print(mark, "B");
        } else {
            if (mark >= 50) {
                print(mark, "C");
            } else {
                print(mark, "Fail");
            }
        }
    }
    mark = mark - 15;
}
