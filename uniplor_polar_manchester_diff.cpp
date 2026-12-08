#include <iostream>
#include <string>
using namespace std;

// convert signal level to a character for display
char sym(int v) {
    if (v > 0) return '+';
    if (v < 0) return '-';
    return '0';
}

int main() {
    string bits;
    cout << "Enter binary data: ";
    cin >> bits;

    // 1. Unipolar NRZ : 1 -> +V, 0 -> 0
    cout << "\nUnipolar NRZ      : ";
    for (char b : bits)
        cout << (b == '1' ? '+' : '0') << ' ';

    // 2. Polar NRZ-L : 1 -> +V, 0 -> -V
    cout << "\nPolar NRZ-L       : ";
    for (char b : bits)
        cout << (b == '1' ? '+' : '-') << ' ';

    // 3. NRZ-I : 1 -> toggle level, 0 -> keep same level
    cout << "\nNRZ-Inverted      : ";
    int level = -1;                       // starting level is low
    for (char b : bits) {
        if (b == '1') level = -level;     // invert on 1
        cout << sym(level) << ' ';
    }

    // 4. Bipolar AMI : 0 -> 0, 1 -> alternate +V / -V
    cout << "\nBipolar AMI       : ";
    int last = -1;                        // so the first '1' becomes +
    for (char b : bits) {
        if (b == '1') {
            last = -last;
            cout << sym(last) << ' ';
        } else {
            cout << "0 ";
        }
    }

    // 5. Manchester : 1 -> low to high (-+), 0 -> high to low (+-)
    cout << "\nManchester        : ";
    for (char b : bits)
        cout << (b == '1' ? "-+" : "+-") << ' ';

    // 6. Differential Manchester :
    //    always a transition in the middle of the bit,
    //    0 -> extra transition at the start, 1 -> no transition at the start
    cout << "\nDiff. Manchester  : ";
    level = 1;                            // assume previous level was high
    for (char b : bits) {
        if (b == '0') level = -level;     // transition at start for 0
        cout << sym(level);               // first half
        level = -level;                   // mid-bit transition (always)
        cout << sym(level) << ' ';        // second half
    }

    cout << endl;
    return 0;
}
