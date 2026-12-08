#include <iostream>
using namespace std;

int main() {
    int total, w, lost;
    cout << "Enter total number of frames : ";
    cin >> total;
    cout << "Enter window size            : ";
    cin >> w;
    cout << "Enter frame number to lose (-1 for none): ";
    cin >> lost;

    bool lostDone = false;   // the chosen frame is lost only the first time
    int base = 0;            // first frame of the current window

    while (base < total) {
        int end = (base + w < total) ? base + w : total;

        // ---- sender sends the whole window ----
        cout << "\n--- Window: frames " << base << " to " << end - 1 << " ---\n";
        for (int i = base; i < end; i++)
            cout << "Sender  : Sent frame " << i << "\n";

        // ---- receiver processes the frames ----
        bool failed = false;
        int lostFrame = -1;

        for (int i = base; i < end; i++) {
            if (!failed && i == lost && !lostDone) {
                cout << "Channel : Frame " << i << " LOST\n";
                lostDone = true;
                failed = true;
                lostFrame = i;
            } else if (failed) {
                cout << "Receiver: Frame " << i << " out of order, DISCARDED\n";
            } else {
                cout << "Receiver: Frame " << i << " accepted, ACK " << i << " sent\n";
            }
        }

        // ---- sender reacts ----
        if (failed) {
            cout << "Sender  : Timeout for frame " << lostFrame
                 << "! Go back and resend from frame " << lostFrame << "\n";
            base = lostFrame;   // frames before this were acknowledged
        } else {
            base = end;         // whole window acknowledged, slide forward
        }
    }

    cout << "\nAll " << total << " frames delivered successfully.\n";
    return 0;
}
