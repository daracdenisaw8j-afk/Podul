
#include <windows.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <random>
#include <chrono>
#include <string>

using namespace std;

const int W = 6;
const int K = 5;
const int P = 3;
const int NUMBER_OF_CARS = 50;

struct Car {
    int id;
    int direction;
    int weight;
    bool ambulance;
    bool waiting;
    int ticket;
    int same_overtakes;
    int opposite_overtakes;
    int arrival_delay;
    int travel_time;
    HANDLE event;
};

vector<Car> cars;

HANDLE bridge_mutex;

int bridge_direction = -1;
int bridge_weight = 0;
int cars_on_bridge = 0;
int next_ticket = 0;

ofstream log_file;
chrono::steady_clock::time_point start_time;

string direction_name(int direction) {
    return direction == 0 ? "N" : "S";
}

string type_name(bool ambulance) {
    return ambulance ? "AMB" : "NORM";
}

long long timestamp_us() {
    return chrono::duration_cast<chrono::microseconds>(
        chrono::steady_clock::now() - start_time
    ).count();
}

void write_log(const Car& car, const string& event) {
    log_file << timestamp_us() << " "
             << car.id << " "
             << direction_name(car.direction) << " "
             << car.weight << " "
             << type_name(car.ambulance) << " "
             << event << " "
             << bridge_weight << "\n";
    log_file.flush();
}

void signal_waiting_cars() {
    for (const Car& car : cars) {
        if (car.waiting) {
            SetEvent(car.event);
        }
    }
}

bool ambulance_waiting() {
    for (const Car& car : cars) {
        if (car.waiting && car.ambulance) {
            return true;
        }
    }
    return false;
}

bool older_ambulance_waiting(const Car& candidate) {
    for (const Car& car : cars) {
        if (car.waiting && car.ambulance &&
            car.ticket < candidate.ticket) {
            return true;
        }
    }
    return false;
}

bool can_enter(const Car& candidate) {
    if (bridge_weight + candidate.weight > W) {
    return false;
}

    if (cars_on_bridge > 0 &&
        bridge_direction != candidate.direction) {
        return false;
    }

    if (candidate.ambulance) {
        return !older_ambulance_waiting(candidate);
    }

    if (ambulance_waiting()) {
        return false;
    }

    for (const Car& car : cars) {
        if (car.waiting && !car.ambulance &&
            car.ticket < candidate.ticket) {

            if (car.direction == candidate.direction &&
                car.same_overtakes >= P) {
                return false;
            }

            if (car.direction != candidate.direction &&
                car.opposite_overtakes >= K) {
                return false;
            }
        }
    }

    return true;
}

void count_overtaking(const Car& entering) {
    if (entering.ambulance) {
        return;
    }

    for (Car& car : cars) {
        if (car.waiting && !car.ambulance &&
            car.ticket < entering.ticket) {

            if (car.direction == entering.direction) {
                car.same_overtakes++;
            } else {
                car.opposite_overtakes++;
            }
        }
    }
}

DWORD WINAPI car_thread(LPVOID parameter) {
    Car* car = static_cast<Car*>(parameter);

    Sleep(car->arrival_delay);

    WaitForSingleObject(bridge_mutex, INFINITE);

    car->ticket = next_ticket++;
    car->waiting = true;

    write_log(*car, "REQ");

    while (!can_enter(*car)) {
        ReleaseMutex(bridge_mutex);

        WaitForSingleObject(car->event, INFINITE);

        WaitForSingleObject(bridge_mutex, INFINITE);
    }

    count_overtaking(*car);

    car->waiting = false;

    if (cars_on_bridge == 0) {
        bridge_direction = car->direction;
    }

    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(*car, "ENTER");

    signal_waiting_cars();

    ReleaseMutex(bridge_mutex);

    Sleep(car->travel_time);

    WaitForSingleObject(bridge_mutex, INFINITE);

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(*car, "EXIT");

    if (cars_on_bridge == 0) {
        bridge_direction = -1;
    }

    signal_waiting_cars();

    ReleaseMutex(bridge_mutex);

    return 0;
}

int main() {
    bridge_mutex = CreateMutex(NULL, FALSE, NULL);

    if (bridge_mutex == NULL) {
        cout << "Eroare la crearea mutexului.\n";
        return 1;
    }

    log_file.open("logs\\final_windows_log.txt");

    if (!log_file.is_open()) {
        cout << "Eroare la deschiderea fisierului de log.\n";
        CloseHandle(bridge_mutex);
        return 1;
    }

    start_time = chrono::steady_clock::now();

    mt19937 generator(
        static_cast<unsigned int>(
            chrono::steady_clock::now().time_since_epoch().count()
        )
    );

    uniform_int_distribution<int> direction_dist(0, 1);
    uniform_int_distribution<int> weight_dist(1, 3);
    uniform_int_distribution<int> ambulance_dist(1, 10);
    uniform_int_distribution<int> arrival_dist(0, 300);
    uniform_int_distribution<int> travel_dist(100, 400);

    cout << "Pornire simulare pod...\n";
    cout << "Greutate maxima: " << W << " tone\n";
    cout << "K = " << K << ", P = " << P << "\n";
    cout << "Numar masini: " << NUMBER_OF_CARS << "\n";

    cars.resize(NUMBER_OF_CARS);

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        cars[i].id = i + 1;
        cars[i].direction = direction_dist(generator);
        cars[i].weight = weight_dist(generator);
        cars[i].ambulance = ambulance_dist(generator) == 1;
        cars[i].waiting = false;
        cars[i].ticket = -1;
        cars[i].same_overtakes = 0;
        cars[i].opposite_overtakes = 0;
        cars[i].arrival_delay = arrival_dist(generator);
        cars[i].travel_time = travel_dist(generator);
        cars[i].event = CreateEvent(NULL, FALSE, FALSE, NULL);

        if (cars[i].event == NULL) {
            cout << "Eroare la crearea evenimentului pentru masina "
                 << cars[i].id << ".\n";

            for (int j = 0; j < i; j++) {
                CloseHandle(cars[j].event);
            }

            log_file.close();
            CloseHandle(bridge_mutex);
            return 1;
        }
    }

    vector<HANDLE> threads;

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        HANDLE thread = CreateThread(
            NULL,
            0,
            car_thread,
            &cars[i],
            0,
            NULL
        );

        if (thread == NULL) {
            cout << "Eroare la crearea firului de executie "
                 << cars[i].id << ".\n";
            continue;
        }

        threads.push_back(thread);
    }

    if (!threads.empty()) {
        WaitForMultipleObjects(
            static_cast<DWORD>(threads.size()),
            threads.data(),
            TRUE,
            INFINITE
        );
    }

    for (HANDLE thread : threads) {
        CloseHandle(thread);
    }

    for (const Car& car : cars) {
        CloseHandle(car.event);
    }

    cout << "Simularea s-a terminat.\n";
    cout << "Log salvat in logs\\final_windows_log.txt\n";

    log_file.close();

    CloseHandle(bridge_mutex);

    return 0;
}
