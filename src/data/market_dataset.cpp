#include "market_dataset.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace quant {

MarketDataset::MarketDataset(std::vector<AssetSeries> assets) {
    if (assets.empty()) {
        return;
    }

    std::vector<AssetSeries> validated;
    validated.reserve(assets.size());
    for (AssetSeries& entry : assets) {
        validate_asset(entry.symbol, entry.bars, validated);
        validated.push_back(std::move(entry));
    }
    commit_assets(std::move(validated));
}

MarketDataset MarketDataset::from_csvs(
    const std::vector<std::pair<std::string, std::string>>& symbol_paths) {
    std::vector<AssetSeries> loaded;
    loaded.reserve(symbol_paths.size());
    for (const auto& [symbol, path] : symbol_paths) {
        loaded.push_back(AssetSeries{symbol, CsvParser(path).parse()});
    }
    return MarketDataset(std::move(loaded));
}

void MarketDataset::add_asset(std::string symbol, std::vector<Bar> bars) {
    validate_asset(symbol, bars, assets_);

    std::vector<AssetSeries> candidate = assets_;
    candidate.push_back(AssetSeries{std::move(symbol), std::move(bars)});
    commit_assets(std::move(candidate));
}

void MarketDataset::add_csv(std::string symbol, const std::string& csv_path) {
    add_asset(std::move(symbol), CsvParser(csv_path).parse());
}

bool MarketDataset::empty() const noexcept {
    return assets_.empty();
}

std::size_t MarketDataset::asset_count() const noexcept {
    return assets_.size();
}

std::size_t MarketDataset::date_count() const noexcept {
    return dates_.size();
}

std::size_t MarketDataset::return_count() const noexcept {
    return returns_.size();
}

const std::vector<std::string>& MarketDataset::symbols() const noexcept {
    return symbols_;
}

const std::vector<std::string>& MarketDataset::dates() const noexcept {
    return dates_;
}

const std::vector<std::string>& MarketDataset::return_dates() const noexcept {
    return return_dates_;
}

const std::vector<std::vector<double>>& MarketDataset::aligned_closes() const noexcept {
    return aligned_closes_;
}

const std::vector<std::vector<double>>& MarketDataset::returns() const noexcept {
    return returns_;
}

const std::vector<Bar>& MarketDataset::raw_bars(std::size_t asset_index) const {
    return assets_.at(asset_index).bars;
}

double MarketDataset::close_at(std::size_t date_index,
                               std::size_t asset_index) const {
    return aligned_closes_.at(date_index).at(asset_index);
}

double MarketDataset::return_at(std::size_t return_index,
                                std::size_t asset_index) const {
    return returns_.at(return_index).at(asset_index);
}

std::vector<double> MarketDataset::asset_returns(std::size_t asset_index) const {
    if (asset_index >= assets_.size()) {
        throw std::out_of_range("asset_index out of range");
    }
    std::vector<double> column;
    column.reserve(returns_.size());
    for (const std::vector<double>& row : returns_) {
        column.push_back(row[asset_index]);
    }
    return column;
}

void MarketDataset::validate_asset(const std::string& symbol,
                                   const std::vector<Bar>& bars,
                                   const std::vector<AssetSeries>& existing) {
    if (symbol.empty()) {
        throw DataError("asset symbol cannot be empty");
    }
    for (const AssetSeries& item : existing) {
        if (item.symbol == symbol) {
            throw DataError("duplicate asset symbol: " + symbol);
        }
    }
    if (bars.size() < 2) {
        throw DataError(symbol + ": need at least 2 bars to compute returns");
    }

    for (std::size_t i = 0; i < bars.size(); ++i) {
        if (bars[i].date.empty()) {
            throw DataError(symbol + ": bar date cannot be empty");
        }
        if (i > 0 && bars[i].date <= bars[i - 1].date) {
            throw DataError(symbol + ": dates must be strictly increasing (at " +
                            bars[i].date + ")");
        }
        if (!std::isfinite(bars[i].close) || bars[i].close <= 0.0) {
            throw DataError(symbol + ": close price must be finite and positive");
        }
    }
}

void MarketDataset::commit_assets(std::vector<AssetSeries> candidate) {
    if (candidate.empty()) {
        assets_.clear();
        symbols_.clear();
        dates_.clear();
        return_dates_.clear();
        aligned_closes_.clear();
        returns_.clear();
        return;
    }

    std::vector<std::string> next_symbols;
    next_symbols.reserve(candidate.size());
    for (const AssetSeries& entry : candidate) {
        next_symbols.push_back(entry.symbol);
    }

    std::vector<std::string> common_dates;
    common_dates.reserve(candidate[0].bars.size());
    for (const Bar& bar : candidate[0].bars) {
        common_dates.push_back(bar.date);
    }

    // Two-pointer intersection runs in O(M + K) because every series is
    // validated to have strictly ascending dates.
    for (std::size_t asset_idx = 1; asset_idx < candidate.size(); ++asset_idx) {
        const std::vector<Bar>& bars = candidate[asset_idx].bars;
        std::vector<std::string> intersected;
        intersected.reserve(std::min(common_dates.size(), bars.size()));

        std::size_t i = 0;
        std::size_t j = 0;
        while (i < common_dates.size() && j < bars.size()) {
            if (common_dates[i] < bars[j].date) {
                ++i;
            } else if (bars[j].date < common_dates[i]) {
                ++j;
            } else {
                intersected.push_back(common_dates[i]);
                ++i;
                ++j;
            }
        }
        common_dates = std::move(intersected);
    }

    if (common_dates.size() < 2) {
        throw DataError(
            "aligned dataset has fewer than 2 common dates across all assets");
    }

    const std::size_t date_count = common_dates.size();
    const std::size_t asset_count = candidate.size();
    const std::size_t return_count = date_count - 1;

    std::vector<std::vector<double>> closes(
        date_count, std::vector<double>(asset_count, 0.0));
    for (std::size_t asset_idx = 0; asset_idx < asset_count; ++asset_idx) {
        const std::vector<Bar>& bars = candidate[asset_idx].bars;
        std::size_t bar_idx = 0;
        for (std::size_t date_idx = 0; date_idx < date_count; ++date_idx) {
            while (bar_idx < bars.size() &&
                   bars[bar_idx].date < common_dates[date_idx]) {
                ++bar_idx;
            }
            closes[date_idx][asset_idx] = bars[bar_idx].close;
        }
    }

    std::vector<std::string> next_return_dates(
        common_dates.begin() + 1, common_dates.end());
    std::vector<std::vector<double>> next_returns(
        return_count, std::vector<double>(asset_count, 0.0));
    for (std::size_t t = 0; t < return_count; ++t) {
        for (std::size_t asset_idx = 0; asset_idx < asset_count; ++asset_idx) {
            next_returns[t][asset_idx] =
                (closes[t + 1][asset_idx] / closes[t][asset_idx]) - 1.0;
        }
    }

    assets_ = std::move(candidate);
    symbols_ = std::move(next_symbols);
    dates_ = std::move(common_dates);
    return_dates_ = std::move(next_return_dates);
    aligned_closes_ = std::move(closes);
    returns_ = std::move(next_returns);
}

}  // namespace quant
