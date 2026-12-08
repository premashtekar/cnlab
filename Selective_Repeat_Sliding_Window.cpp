#include <iostream>
#include <vector>
using namespace std;

int main() {
    int total, w, lost;
    cout << "Enter total number of frames : ";
    cin >> total;
    cout << "Enter window size            : ";
    cin >> w;
    cout << "Enter frame number to lose (-1 for none): ";
    cin >> lost;

    vector<bool> acked(total, false);      // sender: frame acknowledged?
    vector<bool> buffered(total, false);   // receiver: frame waiting in buffer?
    bool lostDone = false;                 // chosen frame is lost only the first time
    int base = 0;                          // first unacknowledged frame (window start)
    int nextDeliver = 0;                   // next frame the receiver must deliver in order

    while (base < total) {
        int end = (base + w < total) ? base + w : total;
        cout << "\n--- Window: frames " << base << " to " << end - 1 << " ---\n";

        int lostFrame = -1;
        for (int i = base; i < end; i++) {
            if (acked[i]) continue;                         // already acknowledged, do not resend

            cout << "Sender  : Sent frame " << i << "\n";

            if (i == lost && !lostDone) {                   // frame lost in channel
                cout << "Channel : Frame " << i << " LOST\n";
                lostDone = true;
                lostFrame = i;
                continue;
            }

            // ---- receiver ----
            if (i == nextDeliver) {                         // frame in order
                cout << "Receiver: Frame " << i << " accepted and delivered\n";
                nextDeliver++;
                while (nextDeliver < total && buffered[nextDeliver]) {   // deliver buffered frames
                    cout << "Receiver: Buffered frame " << nextDeliver << " delivered\n";
                    buffered[nextDeliver] = false;
                    nextDeliver++;
                }
            } else {                                        // frame out of order
                cout << "Receiver: Frame " << i << " out of order, BUFFERED\n";
                buffered[i] = true;
            }
            cout << "Receiver: ACK " << i << " sent\n";     // individual ACK
            acked[i] = true;
        }

        if (lostFrame != -1)
            cout << "Sender  : Timeout for frame " << lostFrame
                 << "! Retransmit ONLY frame " << lostFrame << "\n";

        while (base < total && acked[base]) base++;         // slide the window
    }

    cout << "\nAll " << total << " frames delivered in order.\n";
    return 0;
}
