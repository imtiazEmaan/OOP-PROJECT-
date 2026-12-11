#include "market_dataset.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

void check_impl(bool condition, const char* expr, int line) {
    if (!condition) {
        std::cerr << "CHECK failed at line " << line << ": " << expr << '\n';
        std::exit(1);
    }
}

#define CHECK(expr) check_impl(static_cast<bool>(expr), #expr, __LINE__)

quant::Bar make_bar(const std::string& date, double close) {
    return quant::Bar{date, close, close, close, close, 1000.0};
}

bool approx_equal(double a, double b, double eps = 1e-12) {
    return std::abs(a - b) <= eps;
}

void test_handmade_alignment() {
    std::vector<quant::Bar> asset_a = {
        make_bar("2026-01-01", 100.0),
        make_bar("2026-01-02", 110.0),
        make_bar("2026-01-03", 121.0),
        make_bar("2026-01-05", 133.1),
    };
    std::vector<quant::Bar> asset_b = {
        make_bar("2026-01-02", 200.0),
        make_bar("2026-01-04", 210.0),
        make_bar("2026-01-05", 250.0),
    };

    quant::MarketDataset ds;
    ds.add_asset("A", asset_a);
    ds.add_asset("B", asset_b);

    CHECK(ds.asset_count() == 2);
    CHECK(ds.date_count() == 2);
    CHECK(ds.return_count() == 1);
    CHECK((ds.dates() == std::vector<std::string>{"2026-01-02", "2026-01-05"}));
    CHECK((ds.return_dates() == std::vector<std::string>{"2026-01-05"}));

    CHECK(approx_equal(ds.close_at(0, 0), 110.0));
    CHECK(approx_equal(ds.close_at(1, 0), 133.1));
    CHECK(approx_equal(ds.close_at(0, 1), 200.0));
    CHECK(approx_equal(ds.close_at(1, 1), 250.0));

    // Simple returns over the common dates: 133.1/110 - 1 = 0.21, 250/200 - 1 = 0.25
    CHECK(approx_equal(ds.return_at(0, 0), 0.21));
    CHECK(approx_equal(ds.return_at(0, 1), 0.25));
}

void test_five_real_csvs_alignment() {
    const quant::MarketDataset ds = quant::MarketDataset::from_csvs({
        {"AAPL", "data/aapl_us_d.csv"},
        {"JNJ", "data/jnj_us_d.csv"},
        {"JPM", "data/jpm_us_d.csv"},
        {"MSFT", "data/msft_us_d.csv"},
        {"TLT", "data/tlt_us_d.csv"},
    });

    CHECK(!ds.empty());
    CHECK(ds.asset_count() == 5);
    CHECK(ds.date_count() == 1254);
    CHECK(ds.return_count() == 1253);
    CHECK(ds.raw_bars(3).size() == 1382);  // MSFT starts earlier (2021-03-22)
    CHECK(ds.dates().front() == "2021-09-22");
    CHECK(ds.dates().back() == "2026-09-21");
    CHECK(ds.return_dates().front() == "2021-09-23");
    CHECK(ds.return_dates().back() == "2026-09-21");

    // Verify MSFT was trimmed by date (2021-09-22), not by row index 0 (228.642).
    CHECK(approx_equal(ds.close_at(0, 0), 142.513));
    CHECK(!approx_equal(ds.close_at(0, 3), 228.642));

    // Check first return row matches P_1 / P_0 - 1 for every asset.
    for (std::size_t col = 0; col < ds.asset_count(); ++col) {
        const double expected = ds.close_at(1, col) / ds.close_at(0, col) - 1.0;
        CHECK(approx_equal(ds.return_at(0, col), expected));
        CHECK(ds.asset_returns(col).size() == 1253);
    }
}

void test_single_asset_and_errors() {
    quant::MarketDataset ds;
    ds.add_csv("AAPL", "data/aapl_us_d.csv");
    CHECK(ds.asset_count() == 1);
    CHECK(ds.date_count() == 1254);
    CHECK(ds.return_count() == 1253);

    // Adding a disjoint series (< 2 common dates) must throw and leave ds unchanged.
    bool threw_disjoint = false;
    try {
        ds.add_asset("DISJOINT", {
            make_bar("2030-01-01", 50.0),
            make_bar("2030-01-02", 51.0),
        });
    } catch (const quant::DataError&) {
        threw_disjoint = true;
    }
    CHECK(threw_disjoint);
    CHECK(ds.asset_count() == 1);
    CHECK(ds.date_count() == 1254);

    // Duplicate symbol must throw.
    bool threw_dup = false;
    try {
        ds.add_csv("AAPL", "data/aapl_us_d.csv");
    } catch (const quant::DataError&) {
        threw_dup = true;
    }
    CHECK(threw_dup);
    CHECK(ds.asset_count() == 1);
}

}  // namespace

int main() {
    test_handmade_alignment();
    test_five_real_csvs_alignment();
    test_single_asset_and_errors();

    std::cout << "All MarketDataset tests passed.\n";
    return 0;
}
