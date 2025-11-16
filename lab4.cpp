#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <chrono>
#include <sstream>
#include <shared_mutex>
#include <iomanip>
#include <random>
#include <array>

using namespace std;

class DataStructure {
private:
    static constexpr int FIELD_COUNT = 3;
    array<int, FIELD_COUNT> fields;

    mutable array<shared_mutex, FIELD_COUNT> field_mutexes;

public:
    DataStructure() {
        fields.fill(0);
    }

    int get(int field_num) const {
        if (field_num < 0 || field_num >= FIELD_COUNT) {
            cerr << "Error: Invalid field number " << field_num << endl;
            return -1;
        }

        shared_lock<shared_mutex> lock(field_mutexes[field_num]);
        return fields[field_num];
    }

    void set(int field_num, int value) {
        if (field_num < 0 || field_num >= FIELD_COUNT) {
            cerr << "Error: Invalid field number " << field_num << endl;
            return;
        }

        unique_lock<shared_mutex> lock(field_mutexes[field_num]);
        fields[field_num] = value;
    }

    operator string() const {
        shared_lock<shared_mutex> lock0(field_mutexes[0]);
        shared_lock<shared_mutex> lock1(field_mutexes[1]);
        shared_lock<shared_mutex> lock2(field_mutexes[2]);

        ostringstream oss;
        oss << "[" << fields[0] << ", " << fields[1] << ", " << fields[2] << "]";
        return oss.str();
    }
};

vector<string> loadCommands(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "Cannot open file: " << filename << endl;
        return {};
    }

    vector<string> commands;
    string line;
    while (getline(file, line)) {
        if (!line.empty()) {
            commands.push_back(line);
        }
    }
    file.close();
    return commands;
}


void executeCommands(const vector<string>& commands, DataStructure& ds) {
    for (const auto& cmd : commands) {
        istringstream iss(cmd);
        string operation;
        iss >> operation;

        if (operation == "read") {
            int field_num;
            iss >> field_num;
            ds.get(field_num);
        }
        else if (operation == "write") {
            int field_num, value;
            iss >> field_num >> value;
            ds.set(field_num, value);
        }
        else if (operation == "string") {
            string(ds);
        }
    }
}

void generateTestFile(const string& filename, int num_operations,
    double read0, double write0,
    double read1, double write1,
    double read2, double write2,
    double string_op,
    unsigned int seed) {
    ofstream file(filename);

    mt19937 gen(seed);
    uniform_int_distribution<int> dis(0, 9999);

    for (int i = 0; i < num_operations; i++) {
        int r = dis(gen);
        double r_pct = static_cast<double>(r) / 100.0;
        double cumulative = 0.0;

        cumulative += read0;
        if (r_pct < cumulative) {
            file << "read 0\n";
            continue;
        }

        cumulative += write0;
        if (r_pct < cumulative) {
            file << "write 0 1\n";
            continue;
        }

        cumulative += read1;
        if (r_pct < cumulative) {
            file << "read 1\n";
            continue;
        }

        cumulative += write1;
        if (r_pct < cumulative) {
            file << "write 1 1\n";
            continue;
        }

        cumulative += read2;
        if (r_pct < cumulative) {
            file << "read 2\n";
            continue;
        }

        cumulative += write2;
        if (r_pct < cumulative) {
            file << "write 2 1\n";
            continue;
        }

        file << "string\n";
    }

    file.close();
}

int main() {
    cout << "=== Laboratory work #4 ===" << endl;
    cout << "Student: Babinova Karyna Mykolaivna, K-24" << endl;
    cout << "Variant #4\n" << endl;

    const int NUM_OPERATIONS = 1000000; 
    const int NUM_THREADS_MAX = 3;
    const int NUM_CASES = 3;
    const unsigned int SEED_BASE = 12345;

    cout << "Generating test files..." << endl;
    generateTestFile("test_a1.txt", NUM_OPERATIONS, 15.0, 1.0, 50.0, 3.0, 5.0, 1.0, 25.0, SEED_BASE + 1);
    generateTestFile("test_a2.txt", NUM_OPERATIONS, 15.0, 1.0, 50.0, 3.0, 5.0, 1.0, 25.0, SEED_BASE + 2);
    generateTestFile("test_a3.txt", NUM_OPERATIONS, 15.0, 1.0, 50.0, 3.0, 5.0, 1.0, 25.0, SEED_BASE + 3);

    const double EQUAL_FREQ = 100.0 / 7.0;
    generateTestFile("test_b1.txt", NUM_OPERATIONS, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, SEED_BASE + 4);
    generateTestFile("test_b2.txt", NUM_OPERATIONS, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, SEED_BASE + 5);
    generateTestFile("test_b3.txt", NUM_OPERATIONS, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, EQUAL_FREQ, SEED_BASE + 6);

    generateTestFile("test_c1.txt", NUM_OPERATIONS, 5.0, 30.0, 10.0, 20.0, 5.0, 25.0, 5.0, SEED_BASE + 7);
    generateTestFile("test_c2.txt", NUM_OPERATIONS, 5.0, 30.0, 10.0, 20.0, 5.0, 25.0, 5.0, SEED_BASE + 8);
    generateTestFile("test_c3.txt", NUM_OPERATIONS, 5.0, 30.0, 10.0, 20.0, 5.0, 25.0, 5.0, SEED_BASE + 9);

    cout << "Files generated.\n" << endl;

    DataStructure ds;

    double results[NUM_CASES][NUM_THREADS_MAX];

    const char* file_prefixes[] = { "test_a", "test_b", "test_c" };
    const char* case_names[] = { "matches variant", "equal frequencies", "does not match" };

    for (int case_idx = 0; case_idx < NUM_CASES; case_idx++) {
        char case_letter = 'A' + case_idx;

        cout << "\n--- Case " << case_letter << " (" << case_names[case_idx] << ") ---" << endl;

        for (int num_threads = 1; num_threads <= NUM_THREADS_MAX; num_threads++) {
            cout << "Number of threads: " << num_threads << endl;

            vector<vector<string>> all_commands(num_threads);
            for (int t = 0; t < num_threads; t++) {
                string filename = string(file_prefixes[case_idx]) +
                    to_string(t + 1) + ".txt";
                all_commands[t] = loadCommands(filename);
            }

            auto start_time = chrono::high_resolution_clock::now();

            vector<thread> threads;
            for (int t = 0; t < num_threads; t++) {
                threads.emplace_back(executeCommands, cref(all_commands[t]), ref(ds));
            }

            for (auto& thread : threads) {
                thread.join();
            }

            auto end_time = chrono::high_resolution_clock::now();
            auto duration = chrono::duration_cast<chrono::milliseconds>(
                end_time - start_time);

            cout << "Total execution time: " << duration.count()
                << " ms" << endl;

            results[case_idx][num_threads - 1] = static_cast<double>(duration.count());
        }
    }

    cout << "\n\n=== MEASUREMENT RESULTS (ms) ===" << endl;
    cout << "+---------------------+----------+----------+----------+" << endl;
    cout << "| Case                | 1 thread | 2 threads| 3 threads|" << endl;
    cout << "+---------------------+----------+----------+----------+" << endl;

    for (int i = 0; i < NUM_CASES; i++) {
        char case_letter = 'A' + i;

        cout << "| " << case_letter << " (" << left << setw(15) << case_names[i] << right << ") | ";
        for (int j = 0; j < NUM_THREADS_MAX; j++) {
            cout << setw(8) << fixed << setprecision(1) << results[i][j] << " | ";
        }
        cout << endl;
    }
    cout << "+---------------------+----------+----------+----------+" << endl;

    cout << "\nProgram completed successfully!" << endl;

    return 0;
}