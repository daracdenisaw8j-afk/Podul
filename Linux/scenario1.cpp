#include <iostream>
#include <fstream>
#include <pthread.h>
#include <chrono>
#include <string>

using namespace std;

const int W = 6;

pthread_mutex_t mutex_bridge = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t condition_bridge = PTHREAD_COND_INITIALIZER;

int bridge_direction = -1;
int bridge_weight = 0;
int cars_on_bridge = 0;

bool north_entered = false;
bool south_requested = false;
bool allow_north_exit = false;

ofstream log_file;
chrono::steady_clock::time_point start_time;

struct Car {
    int id;
    int direction;
    int weight;
};

long long timestamp_us() {
    return chrono::duration_cast<chrono::microseconds>(
        chrono::steady_clock::now() - start_time
    ).count();
}

void write_log(const Car& car, const string& event) {
    log_file << timestamp_us() << " "
             << car.id << " "
             << (car.direction == 0 ? "N" : "S") << " "
             << car.weight << " NORM "
             << event << " "
             << bridge_weight << '\n';

    log_file.flush();
}

void* north_car(void* argument) {
    Car* car = static_cast<Car*>(argument);

    pthread_mutex_lock(&mutex_bridge);

    // Solicitarea se inregistreaza inainte de intrarea pe pod.
    write_log(*car, "REQ");

    bridge_direction = car->direction;
    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(*car, "ENTER");

    north_entered = true;
    pthread_cond_broadcast(&condition_bridge);

    while (!allow_north_exit) {
        pthread_cond_wait(&condition_bridge, &mutex_bridge);
    }

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(*car, "EXIT");

    bridge_direction = -1;
    pthread_cond_broadcast(&condition_bridge);

    pthread_mutex_unlock(&mutex_bridge);

    return nullptr;
}

void* south_car(void* argument) {
    Car* car = static_cast<Car*>(argument);

    pthread_mutex_lock(&mutex_bridge);

    // Masina solicita accesul cat timp prima masina este pe pod.
    write_log(*car, "REQ");

    south_requested = true;
    pthread_cond_broadcast(&condition_bridge);

    while (cars_on_bridge > 0 ||
           bridge_weight + car->weight > W) {
        pthread_cond_wait(&condition_bridge, &mutex_bridge);
    }

    bridge_direction = car->direction;
    bridge_weight += car->weight;
    cars_on_bridge++;

    write_log(*car, "ENTER");

    bridge_weight -= car->weight;
    cars_on_bridge--;

    write_log(*car, "EXIT");

    bridge_direction = -1;
    pthread_cond_broadcast(&condition_bridge);

    pthread_mutex_unlock(&mutex_bridge);

    return nullptr;
}

int main() {
    start_time = chrono::steady_clock::now();

    log_file.open("../logs/scenario1_opposite.txt");

    if (!log_file.is_open()) {
        cerr << "Eroare la deschiderea fisierului de log!\n";
        return 1;
    }

    Car north = {1, 0, 3};
    Car south = {2, 1, 2};

    pthread_t thread_north;
    pthread_t thread_south;

    if (pthread_create(&thread_north, nullptr, north_car, &north) != 0) {
        cerr << "Eroare la crearea threadului N.\n";
        log_file.close();
        return 1;
    }

    pthread_mutex_lock(&mutex_bridge);

    while (!north_entered) {
        pthread_cond_wait(&condition_bridge, &mutex_bridge);
    }

    pthread_mutex_unlock(&mutex_bridge);

    if (pthread_create(&thread_south, nullptr, south_car, &south) != 0) {
        cerr << "Eroare la crearea threadului S.\n";

        pthread_mutex_lock(&mutex_bridge);
        allow_north_exit = true;
        pthread_cond_broadcast(&condition_bridge);
        pthread_mutex_unlock(&mutex_bridge);

        pthread_join(thread_north, nullptr);
        log_file.close();
        return 1;
    }

    pthread_mutex_lock(&mutex_bridge);

    while (!south_requested) {
        pthread_cond_wait(&condition_bridge, &mutex_bridge);
    }

    allow_north_exit = true;
    pthread_cond_broadcast(&condition_bridge);

    pthread_mutex_unlock(&mutex_bridge);

    pthread_join(thread_north, nullptr);
    pthread_join(thread_south, nullptr);

    cout << "Scenariul 1 s-a terminat.\n";
    cout << "Log salvat in ../logs/scenario1_opposite.txt\n";

    log_file.close();

    pthread_mutex_destroy(&mutex_bridge);
    pthread_cond_destroy(&condition_bridge);

    return 0;
}

