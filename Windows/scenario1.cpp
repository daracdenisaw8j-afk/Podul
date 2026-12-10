
#include <windows.h>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>

using namespace std;

const int W = 6;

HANDLE bridge_mutex;
HANDLE bridge_changed;
ofstream log_file;

int bridge_weight = 0;
int cars_on_bridge = 0;
int bridge_direction = -1;

chrono::steady_clock::time_point start_time;

void write_log(int id, int direction, int weight, const char* event) {
    auto now = chrono::steady_clock::now();
    auto timestamp = chrono::duration_cast<chrono::microseconds>(
        now - start_time
    ).count();

    log_file << timestamp << " "
             << id << " "
             << (direction == 0 ? "N" : "S") << " "
             << weight << " NORM "
             << event << " "
             << bridge_weight << "\n";

    log_file.flush();
}

void car(int id, int direction, int weight, int delay) {
    this_thread::sleep_for(chrono::milliseconds(delay));

    WaitForSingleObject(bridge_mutex, INFINITE);

    write_log(id, direction, weight, "REQ");

    while ((cars_on_bridge > 0 && bridge_direction != direction) ||
           bridge_weight + weight > W) {

        ReleaseMutex(bridge_mutex);

        WaitForSingleObject(bridge_changed, INFINITE);

        WaitForSingleObject(bridge_mutex, INFINITE);
    }

    if (cars_on_bridge == 0) {
        bridge_direction = direction;
    }

    bridge_weight += weight;
    cars_on_bridge++;

    write_log(id, direction, weight, "ENTER");

    ReleaseMutex(bridge_mutex);

    this_thread::sleep_for(chrono::milliseconds(1000));

    WaitForSingleObject(bridge_mutex, INFINITE);

    bridge_weight -= weight;
    cars_on_bridge--;

    write_log(id, direction, weight, "EXIT");

    if (cars_on_bridge == 0) {
        bridge_direction = -1;
    }

    SetEvent(bridge_changed);

    ReleaseMutex(bridge_mutex);
}

int main() {
    start_time = chrono::steady_clock::now();

    bridge_mutex = CreateMutex(NULL, FALSE, NULL);
    bridge_changed = CreateEvent(NULL, FALSE, FALSE, NULL);

    log_file.open("logs\\scenario1_opposite_windows.txt");

    if (bridge_mutex == NULL ||
        bridge_changed == NULL ||
        !log_file.is_open()) {
        cout << "Eroare la initializare.\n";
        return 1;
    }

    cout << "Pornire scenariul 1...\n";

    thread first(car, 1, 0, 3, 0);
    thread second(car, 2, 1, 2, 200);

    first.join();
    second.join();

    cout << "Scenariul 1 s-a terminat.\n";
    cout << "Log salvat in logs\\scenario1_opposite_windows.txt\n";

    log_file.close();

    CloseHandle(bridge_changed);
    CloseHandle(bridge_mutex);

    return 0;
}
