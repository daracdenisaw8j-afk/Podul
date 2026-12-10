
#include <windows.h>
#include <iostream>
#include <fstream>
#include <chrono>

using namespace std;

const int W = 6;
const int NUMBER_OF_CARS = 7;

struct Car {
    int id;
    int direction;
    int weight;
    bool waiting;
    bool blocker;
    HANDLE event;
    HANDLE requested_event;
    HANDLE entered_event;
    HANDLE done_event;
};

Car cars[NUMBER_OF_CARS];

HANDLE bridge_mutex;
HANDLE release_blockers;
ofstream log_file;

int bridge_weight = 0;
int cars_on_bridge = 0;
int bridge_direction = -1;

chrono::steady_clock::time_point start_time;

void write_log(Car* car, const char* event) {
    auto now = chrono::steady_clock::now();
    auto timestamp = chrono::duration_cast<chrono::microseconds>(
        now - start_time
    ).count();

    log_file << timestamp << " "
             << car->id << " N "
             << car->weight << " NORM "
             << event << " "
             << bridge_weight << "\n";

    log_file.flush();
}

bool can_enter(Car* car) {
    if (cars_on_bridge > 0 && bridge_direction != car->direction) {
        return false;
    }

    return bridge_weight + car->weight <= W;
}

void signal_waiting_cars() {
    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        if (cars[i].waiting) {
            SetEvent(cars[i].event);
        }
    }
}

DWORD WINAPI car_thread(LPVOID parameter) {
    Car* car = static_cast<Car*>(parameter);

    WaitForSingleObject(bridge_mutex, INFINITE);

    car->waiting = true;
    write_log(car, "REQ");
    SetEvent(car->requested_event);

    while (!can_enter(car)) {
        ReleaseMutex(bridge_mutex);

        WaitForSingleObject(car->event, INFINITE);
        WaitForSingleObject(bridge_mutex, INFINITE);
    }

    car->waiting = false;

    if (cars_on_bridge == 0) {
        bridge_direction = car->direction;
    }

    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(car, "ENTER");
    signal_waiting_cars();

    ReleaseMutex(bridge_mutex);

    if (car->blocker) {
        SetEvent(car->entered_event);
        WaitForSingleObject(release_blockers, INFINITE);
    } else {
        Sleep(150);
    }

    WaitForSingleObject(bridge_mutex, INFINITE);

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(car, "EXIT");

    if (cars_on_bridge == 0) {
        bridge_direction = -1;
    }

    signal_waiting_cars();

    ReleaseMutex(bridge_mutex);

    SetEvent(car->done_event);

    return 0;
}

int main() {
    start_time = chrono::steady_clock::now();

    bridge_mutex = CreateMutex(NULL, FALSE, NULL);
    release_blockers = CreateEvent(NULL, TRUE, FALSE, NULL);

    log_file.open("logs\\scenario2_overtaking_windows.txt");

    if (bridge_mutex == NULL ||
        release_blockers == NULL ||
        !log_file.is_open()) {
        cout << "Eroare la initializare.\n";
        return 1;
    }

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        cars[i].event = CreateEvent(NULL, FALSE, FALSE, NULL);
        cars[i].requested_event = CreateEvent(NULL, FALSE, FALSE, NULL);
        cars[i].entered_event = CreateEvent(NULL, FALSE, FALSE, NULL);
        cars[i].done_event = CreateEvent(NULL, FALSE, FALSE, NULL);

        cars[i].direction = 0;
        cars[i].waiting = false;
        cars[i].blocker = false;

        if (cars[i].event == NULL ||
            cars[i].requested_event == NULL ||
            cars[i].entered_event == NULL ||
            cars[i].done_event == NULL) {
            cout << "Eroare la crearea evenimentelor.\n";
            return 1;
        }
    }

    cars[0].id = 1;
    cars[0].weight = 3;
    cars[0].blocker = true;

    cars[1].id = 2;
    cars[1].weight = 2;
    cars[1].blocker = true;

    cars[2].id = 3;
    cars[2].weight = 3;

    for (int i = 3; i < NUMBER_OF_CARS; i++) {
        cars[i].id = i + 1;
        cars[i].weight = 1;
    }

    cout << "Pornire scenariul 2...\n";

    HANDLE threads[NUMBER_OF_CARS];

    threads[0] = CreateThread(NULL, 0, car_thread, &cars[0], 0, NULL);
    WaitForSingleObject(cars[0].entered_event, INFINITE);

    threads[1] = CreateThread(NULL, 0, car_thread, &cars[1], 0, NULL);
    WaitForSingleObject(cars[1].entered_event, INFINITE);

    threads[2] = CreateThread(NULL, 0, car_thread, &cars[2], 0, NULL);
    WaitForSingleObject(cars[2].requested_event, INFINITE);

    for (int i = 3; i < NUMBER_OF_CARS; i++) {
        threads[i] = CreateThread(NULL, 0, car_thread, &cars[i], 0, NULL);
        WaitForSingleObject(cars[i].done_event, INFINITE);
    }

    SetEvent(release_blockers);

    WaitForMultipleObjects(NUMBER_OF_CARS, threads, TRUE, INFINITE);

    cout << "Scenariul 2 s-a terminat.\n";
    cout << "Log salvat in logs\\scenario2_overtaking_windows.txt\n";

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        CloseHandle(threads[i]);
        CloseHandle(cars[i].event);
        CloseHandle(cars[i].requested_event);
        CloseHandle(cars[i].entered_event);
        CloseHandle(cars[i].done_event);
    }

    CloseHandle(release_blockers);
    CloseHandle(bridge_mutex);

    log_file.close();

    return 0;
}
