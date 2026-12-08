#include <iostream>
using namespace std;

int main() {
    char ch;
    cout << "Enter a character: ";
    cin >> ch;

    int code[12] = {0};                         // positions 1..11 (index 0 unused)
    int pos[7] = {3, 5, 6, 7, 9, 10, 11};       // positions for data bits

    // ---------- SENDER ----------
    // place the 7 ASCII bits (MSB first) into data positions
    for (int i = 0; i < 7; i++)
        code[pos[i]] = (ch >> (6 - i)) & 1;

    // calculate parity bits at positions 1, 2, 4, 8 (even parity)
    for (int p = 1; p <= 8; p *= 2) {
        int x = 0;
        for (int i = 1; i <= 11; i++)
            if ((i & p) && i != p) x ^= code[i];
        code[p] = x;
    }

    cout << "\nTransmitted codeword : ";
    for (int i = 1; i <= 11; i++) cout << code[i];

    // ---------- CHANNEL (introduce error) ----------
    int e;
    cout << "\nEnter bit position to corrupt (1-11, 0 for no error): ";
    cin >> e;
    if (e >= 1 && e <= 11) code[e] ^= 1;        // flip that bit

    cout << "Received codeword    : ";
    for (int i = 1; i <= 11; i++) cout << code[i];

    // ---------- RECEIVER ----------
    // syndrome = position of the wrong bit
    int syndrome = 0;
    for (int p = 1; p <= 8; p *= 2) {
        int x = 0;
        for (int i = 1; i <= 11; i++)
            if (i & p) x ^= code[i];
        if (x) syndrome += p;
    }

    if (syndrome == 0) {
        cout << "\n\nNo error detected.";
    } else {
        cout << "\n\nError detected at position " << syndrome;
        code[syndrome] ^= 1;                    // correct it
        cout << "\nCorrected codeword   : ";
        for (int i = 1; i <= 11; i++) cout << code[i];
    }

    // extract the original 7 data bits
    int val = 0;
    for (int i = 0; i < 7; i++)
        val = (val << 1) | code[pos[i]];

    cout << "\nOriginal character   : " << (char)val << endl;
    return 0;
}
