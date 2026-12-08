#include <iostream>
#include <vector>
#include <algorithm>
using namespace std;

const int INF = 1000000000;

int main() {
    int n, m;
    cout << "Enter number of routers: ";
    cin >> n;
    cout << "Enter number of links  : ";
    cin >> m;

    vector<vector<int>> cost(n, vector<int>(n, INF));
    cout << "Enter each link as: router1 router2 cost\n";
    for (int i = 0; i < m; i++) {
        int u, v, c;
        cin >> u >> v >> c;
        u--; v--;
        cost[u][v] = cost[v][u] = c;          // links work both ways
    }

    // ---------- Step 1: LSAs are flooded, every router gets the same database ----------
    cout << "\n--- Link State Database (same on every router in Area 0) ---\n";
    for (int i = 0; i < n; i++) {
        cout << "R" << i + 1 << " is connected to: ";
        for (int j = 0; j < n; j++)
            if (cost[i][j] < INF)
                cout << "R" << j + 1 << "(cost " << cost[i][j] << ")  ";
        cout << "\n";
    }

    // ---------- Step 2: every router runs Dijkstra (SPF) from itself ----------
    for (int src = 0; src < n; src++) {
        vector<int> dist(n, INF), prev(n, -1);
        vector<bool> done(n, false);
        dist[src] = 0;

        for (int k = 0; k < n; k++) {
            int u = -1;
            for (int i = 0; i < n; i++)               // pick closest unvisited router
                if (!done[i] && (u == -1 || dist[i] < dist[u])) u = i;
            if (dist[u] == INF) break;
            done[u] = true;
            for (int v = 0; v < n; v++)               // relax its links
                if (cost[u][v] < INF && dist[u] + cost[u][v] < dist[v]) {
                    dist[v] = dist[u] + cost[u][v];
                    prev[v] = u;
                }
        }

        cout << "\n=== Routing table of R" << src + 1 << " ===\n";
        cout << "Dest\tCost\tNext hop\tPath\n";
        for (int d = 0; d < n; d++) {
            if (d == src) continue;
            if (dist[d] == INF) {
                cout << "R" << d + 1 << "\tunreachable\n";
                continue;
            }
            vector<int> path;                          // rebuild the path
            for (int x = d; x != -1; x = prev[x]) path.push_back(x);
            reverse(path.begin(), path.end());

            cout << "R" << d + 1 << "\t" << dist[d] << "\tR" << path[1] + 1 << "\t\t";
            for (size_t i = 0; i < path.size(); i++) {
                cout << "R" << path[i] + 1;
                if (i + 1 < path.size()) cout << " -> ";
            }
            cout << "\n";
        }
    }
    return 0;
}
