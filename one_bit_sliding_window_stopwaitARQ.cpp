#include <iostream>
#include <cstdlib>
#include <ctime>
using namespace std;

int main() {
    int n;
    cout << "Enter number of frames to send: ";
    cin >> n;
    srand(time(0));

    int seq = 0;        // sender's 1-bit sequence number
    int expected = 0;   // receiver's expected sequence number
    int i = 0;          // frame being sent

    while (i < n) {
        cout << "\nSender  : Sending frame " << i << " (seq = " << seq << ")\n";

        // ---- frame may be lost in the channel ----
        if (rand() % 4 == 0) {
            cout << "Channel : Frame LOST\n";
            cout << "Sender  : Timeout! Retransmitting frame " << i << "\n";
            continue;
        }

        // ---- receiver side ----
        if (seq == expected) {
            cout << "Receiver: Frame " << i << " accepted\n";
            expected = 1 - expected;                 // now expect the other bit
        } else {
            cout << "Receiver: Duplicate frame discarded\n";
        }

        int ack = expected;     // ACK carries the next expected sequence number
        cout << "Receiver: Sending ACK " << ack << "\n";

        // ---- ACK may be lost in the channel ----
        if (rand() % 4 == 0) {
            cout << "Channel : ACK LOST\n";
            cout << "Sender  : Timeout! Retransmitting frame " << i << "\n";
            continue;
        }

        // ---- sender receives ACK ----
        if (ack == 1 - seq) {
            cout << "Sender  : ACK " << ack << " received, send next frame\n";
            seq = 1 - seq;      // flip the sequence bit
            i++;                // move to next frame
        }
    }

    cout << "\nAll " << n << " frames delivered successfully.\n";
    return 0;
}
