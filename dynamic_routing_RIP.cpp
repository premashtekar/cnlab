#include <iostream>
#include <vector>
using namespace std;

const int INF = 16;                 // RIP: 16 hops = unreachable

int main() {
    int n, m;
    cout << "Enter number of routers: ";
    cin >> n;
    cout << "Enter number of links  : ";
    cin >> m;

    vector<vector<bool>> link(n, vector<bool>(n, false));
    cout << "Enter each link as: router1 router2\n";
    for (int i = 0; i < m; i++) {
        int u, v;
        cin >> u >> v;
        u--; v--;
        link[u][v] = link[v][u] = true;
    }

    // ---------- initial tables: a router knows only itself and its neighbours ----------
    vector<vector<int>> dist(n, vector<int>(n, INF));
    vector<vector<int>> nh(n, vector<int>(n, -1));      // next hop
    for (int i = 0; i < n; i++) {
        dist[i][i] = 0;
        nh[i][i] = i;
        for (int j = 0; j < n; j++)
            if (link[i][j]) { dist[i][j] = 1; nh[i][j] = j; }
    }

    // ---------- routers keep exchanging tables with neighbours ----------
    int round = 0;
    bool changed = true;
    while (changed) {
        changed = false;
        round++;
        vector<vector<int>> old = dist;                 // tables the neighbours advertise
        int updates = 0;

        for (int i = 0; i < n; i++)
            for (int k = 0; k < n; k++) {
                if (!link[i][k]) continue;              // k is a neighbour of i
                for (int d = 0; d < n; d++) {
                    int nd = old[k][d] + 1;             // one more hop to go through k
                    if (nd > INF) nd = INF;
                    if (nd < dist[i][d]) {
                        dist[i][d] = nd;
                        nh[i][d] = k;
                        changed = true;
                        updates++;
                    }
                }
            }

        if (changed) cout << "Round " << round << ": " << updates << " route(s) updated\n";
        else         cout << "Round " << round << ": no change -> network has converged\n";
    }

    // ---------- final routing tables ----------
    for (int i = 0; i < n; i++) {
        cout << "\n=== Routing table of R" << i + 1 << " ===\n";
        cout << "Dest\tHops\tNext hop\n";
        for (int d = 0; d < n; d++) {
            if (d == i) continue;
            if (dist[i][d] >= INF) cout << "R" << d + 1 << "\tunreachable\n";
            else cout << "R" << d + 1 << "\t" << dist[i][d] << "\tR" << nh[i][d] + 1 << "\n";
        }
    }
    return 0;
}
