#include "blocking_queue.hpp"

#include <atomic>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

struct TextTask {
    std::size_t line_number;
    std::string text;
};

struct LineResult {
    std::size_t line_number;
    std::size_t word_count;
    int worker_id;
};

constexpr int WORKER_COUNT = 3;
constexpr std::size_t QUEUE_CAPACITY = 8;

std::size_t countWords(const std::string& text) {
    std::istringstream stream(text);
    std::string word;
    std::size_t count = 0;

    while (stream >> word) {
        ++count;
    }

    return count;
}

void producerFunction(
    const std::string& input_path,
    BlockingQueue<TextTask>& tasks,
    std::mutex& error_mutex,
    std::string& producer_error) {

    std::ifstream input(input_path);

    if (!input.is_open()) {
        {
            std::lock_guard<std::mutex> lock(error_mutex);
            producer_error = "Cannot open input file: " + input_path;
        }
        tasks.close();
        return;
    }

    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;
        TextTask task{line_number, line};

        if (!tasks.push(std::move(task))) {
            break;
        }
    }

    if (input.bad()) {
        std::lock_guard<std::mutex> lock(error_mutex);
        producer_error = "An error occurred while reading the input file";
    }

    tasks.close();
}

void consumerFunction(
    int worker_id,
    BlockingQueue<TextTask>& tasks,
    BlockingQueue<LineResult>& results,
    std::atomic<int>& workers_left) {

    TextTask task{};

    while (tasks.pop(task)) {
        LineResult result{
            task.line_number,
            countWords(task.text),
            worker_id
        };

        results.push(std::move(result));
    }

    if (workers_left.fetch_sub(1) == 1) {
        results.close();
    }
}

int main(int argc, char* argv[]) {
    if (argc > 3) {
        std::cerr << "Usage: " << argv[0]
                  << " [input_file] [output_file]\n";
        return 1;
    }

    const std::string input_path = (argc >= 2) ? argv[1] : "sample/input.txt";
    const std::string output_path = (argc >= 3) ? argv[2] : "output.txt";

    if (input_path == output_path) {
        std::cerr << "Input and output files must be different.\n";
        return 1;
    }

    BlockingQueue<TextTask> task_queue(QUEUE_CAPACITY);
    BlockingQueue<LineResult> result_queue(QUEUE_CAPACITY);
    std::atomic<int> workers_left{WORKER_COUNT};

    std::mutex error_mutex;
    std::string producer_error;

    std::vector<std::thread> workers;
    for (int i = 0; i < WORKER_COUNT; ++i) {
        workers.emplace_back(
            consumerFunction,
            i + 1,
            std::ref(task_queue),
            std::ref(result_queue),
            std::ref(workers_left)
        );
    }

    std::thread producer(
        producerFunction,
        std::cref(input_path),
        std::ref(task_queue),
        std::ref(error_mutex),
        std::ref(producer_error)
    );

    std::map<std::size_t, LineResult> results_by_line;
    LineResult result{};

    while (result_queue.pop(result)) {
        results_by_line[result.line_number] = result;
        std::cout << "Line " << result.line_number
                  << " was processed by worker " << result.worker_id << "\n";
    }

    producer.join();
    for (std::thread& worker : workers) {
        worker.join();
    }

    {
        std::lock_guard<std::mutex> lock(error_mutex);
        if (!producer_error.empty()) {
            std::cerr << producer_error << "\n";
            return 1;
        }
    }

    std::ofstream output(output_path);
    if (!output.is_open()) {
        std::cerr << "Cannot open output file: " << output_path << "\n";
        return 1;
    }

    std::size_t total_words = 0;

    for (const auto& entry : results_by_line) {
        const LineResult& line_result = entry.second;
        output << "Line " << line_result.line_number
               << ": " << line_result.word_count << " words"
               << " (worker " << line_result.worker_id << ")\n";
        total_words += line_result.word_count;
    }

    output << "-------------------------\n";
    output << "Total lines: " << results_by_line.size() << "\n";
    output << "Total words: " << total_words << "\n";

    if (!output) {
        std::cerr << "An error occurred while writing the output file.\n";
        return 1;
    }

    std::cout << "\nProcessing completed.\n";
    std::cout << "Lines processed: " << results_by_line.size() << "\n";
    std::cout << "Total words: " << total_words << "\n";
    std::cout << "Result saved to: " << output_path << "\n";

    return 0;
}
