
#include <iostream>
#include <fstream>
#include <pthread.h>
#include <chrono>
#include <string>

using namespace std;

const int W = 6;
const int LIGHT_CARS = 4;

pthread_mutex_t mutex_bridge = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t condition_bridge = PTHREAD_COND_INITIALIZER;

int bridge_weight = 0;
int next_light = 0;

bool allow_lights = false;
bool allow_heavy = false;
bool release_blocker = false;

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

void* blocker_car(void* argument) {
    Car* car = static_cast<Car*>(argument);

    pthread_mutex_lock(&mutex_bridge);

    write_log(*car, "REQ");

    bridge_weight += car->weight;
    write_log(*car, "ENTER");

    pthread_cond_broadcast(&condition_bridge);

    while (!release_blocker)
        pthread_cond_wait(&condition_bridge, &mutex_bridge);

    bridge_weight -= car->weight;
    write_log(*car, "EXIT");

    pthread_cond_broadcast(&condition_bridge);
    pthread_mutex_unlock(&mutex_bridge);

    return nullptr;
}

void* heavy_car(void* argument) {
    Car* car = static_cast<Car*>(argument);

    pthread_mutex_lock(&mutex_bridge);

    write_log(*car, "REQ");

    while (!allow_heavy || bridge_weight + car->weight > W)
        pthread_cond_wait(&condition_bridge, &mutex_bridge);

    bridge_weight += car->weight;
    write_log(*car, "ENTER");

    bridge_weight -= car->weight;
    write_log(*car, "EXIT");

    pthread_mutex_unlock(&mutex_bridge);
    return nullptr;
}

void* light_car(void* argument) {
    Car* car = static_cast<Car*>(argument);
    int index = car->id - 2;

    pthread_mutex_lock(&mutex_bridge);

    write_log(*car, "REQ");

    while (!allow_lights ||
           next_light != index ||
           bridge_weight + car->weight > W) {
        pthread_cond_wait(&condition_bridge, &mutex_bridge);
    }

    bridge_weight += car->weight;
    write_log(*car, "ENTER");

    bridge_weight -= car->weight;
    write_log(*car, "EXIT");

    next_light++;

    if (next_light == LIGHT_CARS) {
        allow_lights = false;
        allow_heavy = true;
        release_blocker = true;
    }

    pthread_cond_broadcast(&condition_bridge);
    pthread_mutex_unlock(&mutex_bridge);

    return nullptr;
}

int main() {
    start_time = chrono::steady_clock::now();

    log_file.open("../logs/scenario2_overtaking.txt");

    if (!log_file.is_open()) {
        cerr << "Eroare la deschiderea fisierului de log!\n";
        return 1;
    }

    Car blocker = {10, 0, 2};
    Car heavy = {1, 0, 5};

    Car lights[LIGHT_CARS];

    for (int i = 0; i < LIGHT_CARS; i++)
        lights[i] = {i + 2, 0, 1};

    pthread_t blocker_thread;
    pthread_t heavy_thread;
    pthread_t light_threads[LIGHT_CARS];

    if (pthread_create(&blocker_thread, nullptr,
                       blocker_car, &blocker) != 0) {
        cerr << "Eroare la crearea threadului blocant.\n";
        return 1;
    }

    pthread_mutex_lock(&mutex_bridge);

    while (bridge_weight != 2)
        pthread_cond_wait(&condition_bridge, &mutex_bridge);

    pthread_mutex_unlock(&mutex_bridge);

    if (pthread_create(&heavy_thread, nullptr,
                       heavy_car, &heavy) != 0) {
        cerr << "Eroare la crearea threadului greu.\n";
        return 1;
    }

    pthread_mutex_lock(&mutex_bridge);
    allow_lights = true;
    pthread_cond_broadcast(&condition_bridge);
    pthread_mutex_unlock(&mutex_bridge);

    for (int i = 0; i < LIGHT_CARS; i++) {
        if (pthread_create(&light_threads[i], nullptr,
                           light_car, &lights[i]) != 0) {
            cerr << "Eroare la crearea unui thread usor.\n";
            return 1;
        }
    }

    for (int i = 0; i < LIGHT_CARS; i++)
        pthread_join(light_threads[i], nullptr);

    pthread_join(blocker_thread, nullptr);
    pthread_join(heavy_thread, nullptr);

    log_file.close();

    cout << "Scenariul 2 s-a terminat.\n";
    cout << "Log salvat in ../logs/scenario2_overtaking.txt\n";

    pthread_mutex_destroy(&mutex_bridge);
    pthread_cond_destroy(&condition_bridge);

    return 0;
}

