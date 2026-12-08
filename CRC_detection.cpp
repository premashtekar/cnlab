#include <iostream>
#include <string>
using namespace std;

// XOR two bit-strings (skips the first bit, because it always becomes 0)
string xorStr(string a, string b) {
    string r = "";
    for (int i = 1; i < b.length(); i++)
        r += (a[i] == b[i]) ? '0' : '1';
    return r;
}

// modulo-2 division, returns the remainder
string mod2div(string dividend, string divisor) {
    int n = divisor.length();
    string tmp = dividend.substr(0, n);
    int pos = n;

    while (pos <= dividend.length()) {
        if (tmp[0] == '1')
            tmp = xorStr(divisor, tmp);          // divide by generator
        else
            tmp = xorStr(string(n, '0'), tmp);   // divide by all zeros

        if (pos < dividend.length())
            tmp += dividend[pos];                // bring down next bit
        pos++;
    }
    return tmp;                                  // remainder (n-1 bits)
}

int main() {
    string data, gen;
    cout << "Enter data bits      : ";
    cin >> data;
    cout << "Enter generator bits : ";
    cin >> gen;

    // ---------- SENDER ----------
    string padded = data + string(gen.length() - 1, '0');   // append zeros
    string crc = mod2div(padded, gen);
    string codeword = data + crc;

    cout << "\nCRC (remainder)      : " << crc;
    cout << "\nTransmitted codeword : " << codeword;

    // ---------- CHANNEL ----------
    int e;
    cout << "\n\nEnter bit position to corrupt (1-" << codeword.length()
         << ", 0 for no error): ";
    cin >> e;
    string received = codeword;
    if (e >= 1 && e <= (int)received.length())
        received[e - 1] = (received[e - 1] == '0') ? '1' : '0';

    cout << "Received codeword    : " << received;

    // ---------- RECEIVER ----------
    string rem = mod2div(received, gen);
    cout << "\nRemainder at receiver: " << rem;

    if (rem.find('1') == string::npos)
        cout << "\n\nNo error detected. Data accepted.";
    else
        cout << "\n\nError detected! Frame rejected, ask for retransmission.";

    cout << endl;
    return 0;
}
