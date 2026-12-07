#pragma once

// CsvParser: reads OHLCV bars out of a CSV file

#include <cstddef>     
#include <stdexcept>  
#include <string>     
#include <vector>     

namespace quant {

// One row of the CSV file is one trading day for one asset
struct Bar {
    std::string date;   
    double open{};
    double high{};
    double low{};
    double close{};
    double volume{};    
};

// Thrown when a data file is invalid. Its message holds "file:line: reason"
class DataError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class CsvParser {
public:
    explicit CsvParser(const std::string& path);

    // Reads the whole file and returns one Bar per row
    // Throws DataError at the first invalid row
    std::vector<Bar> parse() const;

private:
    std::string path_; 

     Bar parse_line(const std::string& line, std::size_t line_no) const;
    double to_number(const std::string& field, const std::string& name,
                     std::size_t line_no) const;
    [[noreturn]] void fail(std::size_t line_no, const std::string& reason) const;

    static void strip_carriage_return(std::string& line);
    static bool is_iso_date(const std::string& s);
};

} 