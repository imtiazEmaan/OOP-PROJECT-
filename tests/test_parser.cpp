
#include "csv_parser.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::vector<std::string> files;
    if (argc > 1) {
        files.push_back(argv[1]);
    } else {
        files = {"data/aapl_us_d.csv", "data/jnj_us_d.csv", "data/jpm_us_d.csv",
                 "data/msft_us_d.csv", "data/tlt_us_d.csv"};
    }

    for (const std::string& file : files) {
        try {
            std::vector<quant::Bar> bars = quant::CsvParser(file).parse();
            std::cout << file << ": " << bars.size() << " bars, "
                      << bars.front().date << " .. " << bars.back().date
                      << ", first close " << bars.front().close << '\n';
        } catch (const quant::DataError& e) {
            std::cout << "ERROR  " << e.what() << '\n';
            return 1;
        }
    }
    return 0;
}