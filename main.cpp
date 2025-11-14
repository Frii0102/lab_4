#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
#include <shared_mutex>
#include <mutex>
#include <random>
#include <iomanip>
#include <new>

using namespace std;

const size_t CACHE_LINE_SIZE = 64;

struct alignas(CACHE_LINE_SIZE) PaddedField {
    int field = 0;
};

struct alignas(CACHE_LINE_SIZE) PaddedMutex {
    mutable shared_mutex mtx;
};

class ThreadSafeStructure {
private:
    PaddedField p_field0;
    PaddedMutex p_mtx0;

    PaddedField p_field1;
    PaddedMutex p_mtx1;

    PaddedField p_field2;
    PaddedMutex p_mtx2;

public:
    ThreadSafeStructure() = default;

    void write(int field_num, int value) {
        switch (field_num) {
            case 0: {
                unique_lock<shared_mutex> lock(p_mtx0.mtx);
                p_field0.field = value;
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                break;
            }
            case 1: {
                unique_lock<shared_mutex> lock(p_mtx1.mtx);
                p_field1.field = value;
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                break;
            }
            case 2: {
                unique_lock<shared_mutex> lock(p_mtx2.mtx);
                p_field2.field = value;
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                break;
            }
        }
    }

    int read(int field_num) const {
        switch (field_num) {
            case 0: {
                shared_lock<shared_mutex> lock(p_mtx0.mtx);
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                return p_field0.field;
            }
            case 1: {
                shared_lock<shared_mutex> lock(p_mtx1.mtx);
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                return p_field1.field;
            }
            case 2: {
                shared_lock<shared_mutex> lock(p_mtx2.mtx);
                this_thread::sleep_for(chrono::microseconds(100)); // ЗМІНЕНО
                return p_field2.field;
            }
        }
        return -1;
    }

    string get_string() const {
        shared_lock<shared_mutex> lock0(p_mtx0.mtx);
        shared_lock<shared_mutex> lock1(p_mtx1.mtx);
        shared_lock<shared_mutex> lock2(p_mtx2.mtx);

        this_thread::sleep_for(chrono::microseconds(200)); // ЗМІНЕНО

        return to_string(p_field0.field) + ";" +
               to_string(p_field1.field) + ";" +
               to_string(p_field2.field);
    }
};

vector<double> probabilities = {0.01, 0.40, 0.01, 0.05, 0.01, 0.05, 0.47};
const int TOTAL_OPERATIONS = 300000;

mutex rand_mtx;
mt19937 gen(chrono::high_resolution_clock::now().time_since_epoch().count());
uniform_real_distribution<> dis(0.0, 1.0);
uniform_int_distribution<> val_dis(1, 1000);

string generate_operation() {
    double p;
    {
        lock_guard<mutex> lock(rand_mtx);
        p = dis(gen);
    }

    double cumulative_p = 0.0;
    for (int i = 0; i < probabilities.size(); ++i) {
        cumulative_p += probabilities[i];
        if (p <= cumulative_p) {
            switch (i) {
                case 0: return "write 0 " + to_string(val_dis(gen));
                case 1: return "read 0";
                case 2: return "write 1 " + to_string(val_dis(gen));
                case 3: return "read 1";
                case 4: return "write 2 " + to_string(val_dis(gen));
                case 5: return "read 2";
                case 6: return "string";
            }
        }
    }
    return "string";
}

void generate_action_files(int num_threads) {
    int ops_per_thread = TOTAL_OPERATIONS / num_threads;
    for (int i = 0; i < num_threads; ++i) {
        ofstream outfile("thread_" + to_string(i) + ".txt");
        for (int j = 0; j < ops_per_thread; ++j) {
            outfile << generate_operation() << "\n";
        }
    }
    cout << "...Згенеровано " << num_threads << " файли для " << num_threads
         << " потоків (" << ops_per_thread << " оп. кожен).\n";
}

void worker(int thread_id, ThreadSafeStructure& structure) {
    ifstream infile("thread_" + to_string(thread_id) + ".txt");
    string line;
    string command;
    int field_num, value;

    while (getline(infile, line)) {
        size_t first_space = line.find(' ');
        if (first_space == string::npos) {
            command = line;
        } else {
            command = line.substr(0, first_space);
            size_t second_space = line.find(' ', first_space + 1);
            if (second_space == string::npos) {
                field_num = stoi(line.substr(first_space + 1));
            } else {
                field_num = stoi(line.substr(first_space + 1, second_space - first_space - 1));
                value = stoi(line.substr(second_space + 1));
            }
        }

        if (command == "write") {
            structure.write(field_num, value);
        } else if (command == "read") {
            structure.read(field_num);
        } else if (command == "string") {
            structure.get_string();
        }
    }
}

double run_test(int num_threads) {
    ThreadSafeStructure structure;
    vector<thread> threads;

    auto start_time = chrono::high_resolution_clock::now();

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back(worker, i, ref(structure));
    }

    for (auto& th : threads) {
        th.join();
    }

    auto end_time = chrono::high_resolution_clock::now();
    chrono::duration<double, milli> duration = end_time - start_time;

    return duration.count();
}

int main() {
    cout << fixed << setprecision(2);

    cout << "Генерація файлів...\n";
    generate_action_files(1);
    generate_action_files(2);
    generate_action_files(3);
    cout << "\nЗапуск тестів...\n\n";

    vector<double> timings;

    double time_1 = run_test(1);
    timings.push_back(time_1);
    cout << "[Тест 1 потік]\n";
    cout << "Загальний час: " << time_1 << " ms\n\n";

    double time_2 = run_test(2);
    timings.push_back(time_2);
    cout << "[Тест 2 потоки]\n";
    cout << "Загальний час: " << time_2 << " ms\n";
    cout << "(Прискорення: " << (time_1 / time_2) << "x)\n\n";

    double time_3 = run_test(3);
    timings.push_back(time_3);
    cout << "[Тест 3 потоки]\n";
    cout << "Загальний час: " << time_3 << " ms\n";
    cout << "(Прискорення: " << (time_1 / time_3) << "x)\n\n";

    cout << "Тестування завершено.\n";

    return 0;
}