
#include <iostream>
#include <fstream>
#include <pthread.h>
#include <chrono>
#include <string>
#include <vector>
#include <random>
#include <thread>

using namespace std;

const int W = 6;
const int K = 5;
const int P = 3;
const int NUMBER_OF_CARS = 50;

pthread_mutex_t bridge_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t bridge_condition = PTHREAD_COND_INITIALIZER;

int bridge_direction = -1;
int bridge_weight = 0;
int cars_on_bridge = 0;
int next_ticket = 0;

ofstream log_file;
chrono::steady_clock::time_point start_time;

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
};

vector<Car> cars;

long long timestamp_us() {
    return chrono::duration_cast<chrono::microseconds>(
        chrono::steady_clock::now() - start_time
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
    for (const Car& car : cars) {
        if (car.waiting && car.ambulance)
            return true;
    }
    return false;
}

bool older_ambulance_waiting(const Car& candidate) {
    for (const Car& car : cars) {
        if (car.waiting && car.ambulance &&
            car.ticket < candidate.ticket)
            return true;
    }
    return false;
}

bool can_enter(const Car& candidate) {
    if (bridge_weight + candidate.weight > W)
        return false;

    if (cars_on_bridge > 0 &&
        bridge_direction != candidate.direction)
        return false;

    if (candidate.ambulance)
        return !older_ambulance_waiting(candidate);

    if (ambulance_waiting())
        return false;

    for (const Car& car : cars) {
        if (!car.waiting || car.ambulance ||
            car.ticket >= candidate.ticket)
            continue;

        if (car.direction == candidate.direction) {
            if (car.same_overtakes >= P)
                return false;
        } else {
            if (car.opposite_overtakes >= K)
                return false;
        }
    }

    return true;
}

void count_overtaking(const Car& entering) {
    if (entering.ambulance)
        return;

    for (Car& car : cars) {
        if (!car.waiting || car.ambulance ||
            car.ticket >= entering.ticket)
            continue;

        if (car.direction == entering.direction)
            car.same_overtakes++;
        else
            car.opposite_overtakes++;
    }
}

void* car_thread(void* argument) {
    Car* car = static_cast<Car*>(argument);

    this_thread::sleep_for(
        chrono::milliseconds(car->arrival_delay)
    );

    pthread_mutex_lock(&bridge_mutex);

    car->ticket = next_ticket++;
    car->waiting = true;

    write_log(*car, "REQ");

    while (!can_enter(*car))
        pthread_cond_wait(&bridge_condition, &bridge_mutex);

    count_overtaking(*car);
    car->waiting = false;

    if (cars_on_bridge == 0)
        bridge_direction = car->direction;

    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(*car, "ENTER");

    pthread_cond_broadcast(&bridge_condition);
    pthread_mutex_unlock(&bridge_mutex);

    this_thread::sleep_for(
        chrono::milliseconds(car->travel_time)
    );

    pthread_mutex_lock(&bridge_mutex);

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(*car, "EXIT");

    if (cars_on_bridge == 0)
        bridge_direction = -1;

    pthread_cond_broadcast(&bridge_condition);
    pthread_mutex_unlock(&bridge_mutex);

    return nullptr;
}

int main() {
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

    start_time = chrono::steady_clock::now();

    log_file.open("../logs/final_linux_log.txt");

    if (!log_file.is_open()) {
        cerr << "Eroare la deschiderea fisierului de log!\n";
        return 1;
    }

    cars.reserve(NUMBER_OF_CARS);

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        Car car;

        car.id = i + 1;
        car.direction = direction_dist(generator);
        car.weight = weight_dist(generator);
        car.ambulance = ambulance_dist(generator) == 1;
        car.waiting = false;
        car.ticket = -1;
        car.same_overtakes = 0;
        car.opposite_overtakes = 0;
        car.arrival_delay = arrival_dist(generator);
        car.travel_time = travel_dist(generator);

        cars.push_back(car);
    }

    vector<pthread_t> threads(NUMBER_OF_CARS);

    cout << "Pornire simulare pod...\n";
    cout << "Greutate maxima: " << W << " tone\n";
    cout << "K = " << K << ", P = " << P << '\n';
    cout << "Numar masini: " << NUMBER_OF_CARS << '\n';

    int created = 0;

    for (int i = 0; i < NUMBER_OF_CARS; i++) {
        if (pthread_create(
                &threads[i], nullptr, car_thread, &cars[i]) != 0) {
            cerr << "Eroare la crearea unui thread.\n";
            break;
        }
        created++;
    }

    for (int i = 0; i < created; i++)
        pthread_join(threads[i], nullptr);

    cout << "Simularea s-a terminat.\n";
    cout << "Log salvat in ../logs/final_linux_log.txt\n";

    log_file.close();

    pthread_mutex_destroy(&bridge_mutex);
    pthread_cond_destroy(&bridge_condition);

    return 0;
}
