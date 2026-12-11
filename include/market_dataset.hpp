#pragma once

#include "csv_parser.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace quant {

/// Named OHLCV bar series for a single asset prior to date alignment.
struct AssetSeries {
    std::string symbol;
    std::vector<Bar> bars;
};

/// Aligns multiple asset bar series by common trading dates and computes
/// daily simple returns R[t][i] = P[t+1][i] / P[t][i] - 1.
class MarketDataset {
public:
    MarketDataset() = default;

    /// Validates and date-aligns an initial collection of asset series.
    explicit MarketDataset(std::vector<AssetSeries> assets);

    /// Loads each (symbol, csv_path) pair via CsvParser and aligns by date.
    static MarketDataset from_csvs(
        const std::vector<std::pair<std::string, std::string>>& symbol_paths);

    /// Appends an in-memory bar series and recomputes the common-date alignment.
    /// Strong exception safety: leaves the dataset unchanged if validation or
    /// alignment fails.
    void add_asset(std::string symbol, std::vector<Bar> bars);

    /// Parses a CSV file via CsvParser and appends it as an asset.
    void add_csv(std::string symbol, const std::string& csv_path);

    bool empty() const noexcept;
    std::size_t asset_count() const noexcept;
    std::size_t date_count() const noexcept;
    std::size_t return_count() const noexcept;

    const std::vector<std::string>& symbols() const noexcept;
    const std::vector<std::string>& dates() const noexcept;
    const std::vector<std::string>& return_dates() const noexcept;
    const std::vector<std::vector<double>>& aligned_closes() const noexcept;
    const std::vector<std::vector<double>>& returns() const noexcept;

    /// Returns the original unaligned bars for one asset (for diagnostics/UI).
    const std::vector<Bar>& raw_bars(std::size_t asset_index) const;

    /// Aligned close price at (date_index, asset_index).
    double close_at(std::size_t date_index, std::size_t asset_index) const;

    /// Daily simple return at (return_index, asset_index).
    double return_at(std::size_t return_index, std::size_t asset_index) const;

    /// Returns the full aligned simple-return column for one asset.
    std::vector<double> asset_returns(std::size_t asset_index) const;

private:
    static void validate_asset(const std::string& symbol,
                               const std::vector<Bar>& bars,
                               const std::vector<AssetSeries>& existing);

    void commit_assets(std::vector<AssetSeries> candidate);

    std::vector<AssetSeries> assets_;
    std::vector<std::string> symbols_;
    std::vector<std::string> dates_;
    std::vector<std::string> return_dates_;
    std::vector<std::vector<double>> aligned_closes_;
    std::vector<std::vector<double>> returns_;
};

}  // namespace quant
