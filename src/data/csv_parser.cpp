#include "csv_parser.hpp"

#include <algorithm>   
#include <cctype>      
#include <cmath>      
#include <fstream>     
#include <sstream>     

namespace quant {

namespace {
const char* const kExpectedHeader = "Date,Open,High,Low,Close,Volume";
constexpr std::size_t kFieldCount = 6;
}

CsvParser::CsvParser(const std::string& path) : path_(path) {}

// ---------------------------------------------------------------------------
// parse(): open the file, check the header, parse every remaining line.
// ---------------------------------------------------------------------------
std::vector<Bar> CsvParser::parse() const {
    std::ifstream in(path_);   // RAII: the file closes when 'in' goes out of scope
    if (!in) throw DataError("cannot open file: " + path_);

    std::string line;
    std::size_t line_no = 1;   // numbered like a text editor: the header is line 1

    if (!std::getline(in, line)) fail(line_no, "file is empty");
    strip_carriage_return(line);
    if (line != kExpectedHeader)
        fail(line_no, "unexpected header \"" + line + "\", expected \"" +
                          kExpectedHeader + "\"");

    std::vector<Bar> bars;
    while (std::getline(in, line)) {   // stops by itself at the end of the file
        ++line_no;
        strip_carriage_return(line);
        if (line.empty()) continue;    // tolerate a blank line at the end

        Bar bar = parse_line(line, line_no);
        if (!bars.empty() && bar.date <= bars.back().date)
            fail(line_no, "date " + bar.date + " is not after previous date " +
                              bars.back().date);
        bars.push_back(bar);
    }

    if (bars.size() < 2)
        throw DataError(path_ + ": need at least 2 data rows to compute a return");
    return bars;
}

// ---------------------------------------------------------------------------
// parse_line(): split one line into 6 fields, convert, validate.
// ---------------------------------------------------------------------------
Bar CsvParser::parse_line(const std::string& line, std::size_t line_no) const {
    std::vector<std::string> fields;
    std::stringstream ss(line);
    std::string field;
    while (std::getline(ss, field, ',')) fields.push_back(field);
    if (!line.empty() && line.back() == ',') fields.emplace_back();   // "a,b," has 3 fields

    if (fields.size() != kFieldCount)
        fail(line_no, "expected " + std::to_string(kFieldCount) + " fields, found " +
                          std::to_string(fields.size()));

    Bar b;
    b.date = fields[0];
    if (!is_iso_date(b.date)) fail(line_no, "invalid date \"" + b.date + "\"");

    b.open   = to_number(fields[1], "Open",   line_no);
    b.high   = to_number(fields[2], "High",   line_no);
    b.low    = to_number(fields[3], "Low",    line_no);
    b.close  = to_number(fields[4], "Close",  line_no);
    b.volume = to_number(fields[5], "Volume", line_no);

    if (b.open <= 0 || b.high <= 0 || b.low <= 0 || b.close <= 0)
        fail(line_no, "prices must be positive");
    if (b.volume < 0)
        fail(line_no, "volume must be non-negative");
    if (b.low > std::min(b.open, b.close) || b.high < std::max(b.open, b.close))
        fail(line_no, "inconsistent OHLC: need low <= open,close <= high");
    return b;
}

// ---------------------------------------------------------------------------
// to_number(): text -> double, rejecting empty, "abc", "12.5abc", inf, nan.
// ---------------------------------------------------------------------------
double CsvParser::to_number(const std::string& field, const std::string& name,
                            std::size_t line_no) const {
    if (field.empty()) fail(line_no, name + " is empty");

    std::size_t used = 0;
    double value = 0.0;
    try {
        value = std::stod(field, &used);
    } catch (const std::exception&) {
        fail(line_no, name + " is not a number: \"" + field + "\"");
    }
    if (used != field.size())   // stod("12.5abc") returns 12.5 and stops at 'a'
        fail(line_no, name + " has trailing characters: \"" + field + "\"");
    if (!std::isfinite(value))
        fail(line_no, name + " is not finite");
    return value;
}

// ---------------------------------------------------------------------------
// fail(): build "file:line: reason" and throw Never returns.
// ---------------------------------------------------------------------------
void CsvParser::fail(std::size_t line_no, const std::string& reason) const {
    throw DataError(path_ + ":" + std::to_string(line_no) + ": " + reason);
}

void CsvParser::strip_carriage_return(std::string& line) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
}
bool CsvParser::is_iso_date(const std::string& s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    for (std::size_t i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    const int month = std::stoi(s.substr(5, 2));
    const int day   = std::stoi(s.substr(8, 2));
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

} 