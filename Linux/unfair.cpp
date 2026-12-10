
#include <iostream>
#include <fstream>
#include <pthread.h>
#include <unistd.h>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <vector>
#include <string>

using namespace std;

const int W = 6;
const int NUMBER_OF_CARS = 50;

struct Car {
    int id;
    int direction;
    int weight;
    bool ambulance;
    bool waiting;
    int ticket;
    int travel_time;
    int arrival_delay;
};

pthread_mutex_t bridge_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t bridge_cond = PTHREAD_COND_INITIALIZER;

int bridge_direction = -1;
int bridge_weight = 0;
int cars_on_bridge = 0;
int next_ticket = 0;

Car* all_cars = nullptr;

ofstream log_file;
chrono::steady_clock::time_point start_time;

long long timestamp_us() {
    auto now = chrono::steady_clock::now();
    return chrono::duration_cast<chrono::microseconds>(
        now - start_time
    ).count();
}

void write_log(const Car& car, const string& event) {
    log_file << timestamp_us() << " "
             << car.id << " "
             << (car.direction == 0 ? "N" : "S") << " "
             << car.weight << " "
             << (car.ambulance ? "AMB" : "NORM") << " "
             << event << " "
             << bridge_weight << '\n';
    log_file.flush();
}

bool ambulance_waiting() {
    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        if (all_cars[i].waiting && all_cars[i].ambulance)
            return true;
    }
    return false;
}

bool oldest_ambulance(const Car& car) {
    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        if (all_cars[i].waiting &&
            all_cars[i].ambulance &&
            all_cars[i].ticket < car.ticket)
            return false;
    }
    return true;
}

bool can_enter(const Car& car) {
    if (bridge_weight + car.weight > W)
        return false;

    if (cars_on_bridge > 0 &&
        bridge_direction != car.direction)
        return false;

    if (car.ambulance)
        return oldest_ambulance(car);

    if (ambulance_waiting())
        return false;

    return true;
}

void* car_thread(void* argument) {
    Car* car = static_cast<Car*>(argument);

    usleep(car->arrival_delay * 1000);

    pthread_mutex_lock(&bridge_mutex);

    car->ticket = next_ticket++;
    car->waiting = true;

    write_log(*car, "REQ");

    while (!can_enter(*car))
        pthread_cond_wait(&bridge_cond, &bridge_mutex);

    car->waiting = false;

    if (cars_on_bridge == 0)
        bridge_direction = car->direction;

    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(*car, "ENTER");

    pthread_cond_broadcast(&bridge_cond);
    pthread_mutex_unlock(&bridge_mutex);

    usleep(car->travel_time * 1000);

    pthread_mutex_lock(&bridge_mutex);

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(*car, "EXIT");

    if (cars_on_bridge == 0)
        bridge_direction = -1;

    pthread_cond_broadcast(&bridge_cond);
    pthread_mutex_unlock(&bridge_mutex);

    return nullptr;
}

int main() {
    srand(time(nullptr));

    start_time = chrono::steady_clock::now();

    log_file.open("../logs/unfair_log.txt");

    if (!log_file.is_open()) {
        cerr << "Eroare la deschiderea fisierului de log!\n";
        return 1;
    }

    vector<Car> cars(NUMBER_OF_CARS);
    vector<pthread_t> threads(NUMBER_OF_CARS);

    all_cars = cars.data();

    cout << "Pornire simulare pod...\n";
    cout << "Greutate maxima: " << W << " tone\n";
    cout << "Numar masini: " << NUMBER_OF_CARS << "\n\n";

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        cars[i].id = i + 1;
        cars[i].direction = rand() % 2;
        cars[i].weight = 1 + rand() % 3;
        cars[i].ambulance = (rand() % 10 == 0);
        cars[i].waiting = false;
        cars[i].ticket = -1;
        cars[i].travel_time = 200 + rand() % 800;
        cars[i].arrival_delay = rand() % 100;
    }

    int created = 0;

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        int result = pthread_create(
            &threads[i],
            nullptr,
            car_thread,
            &cars[i]
        );

        if (result != 0) {
            cerr << "Eroare la crearea threadului " << i + 1 << "\n";
            break;
        }

        created++;
    }

    for (int i = 0; i < created; i++)
        pthread_join(threads[i], nullptr);

    cout << "Simularea s-a terminat.\n";
    cout << "Log salvat in ../logs/unfair_log.txt\n";

    log_file.close();

    pthread_mutex_destroy(&bridge_mutex);
    pthread_cond_destroy(&bridge_cond);

    return 0;
}
