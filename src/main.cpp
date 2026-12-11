#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>

#include "Aggregate.h"
#include "Filter.h"
#include "Table.h"
#include "Transform.h"

int main() {
    Table trades;
    trades.addColumn<std::int64_t>("timestamp");
    trades.addColumn<std::string>("symbol");
    trades.addColumn<double>("price");
    trades.addColumn<double>("volume");

    trades.appendRow(std::int64_t{1720000001}, std::string{"BTC"}, 65000.0, 0.15);
    trades.appendRow(std::int64_t{1720000002}, std::string{"ETH"}, 3400.0, 2.00);
    trades.appendRow(std::int64_t{1720000003}, std::string{"BTC"}, 65100.0, 0.30);
    trades.appendRow(std::int64_t{1720000004}, std::string{"BTC"}, 1000.0, 1.00);

    const auto& symbols = trades.getColumn<std::string>("symbol");
    const auto& prices = trades.getColumn<double>("price");
    const auto& volumes = trades.getColumn<double>("volume");

    const auto selected = filterIndices(prices, [](double price) { return price > 1000.0; });
    const auto tradeValues = transformColumns(
        prices, volumes, [](double price, double volume) { return price * volume; });
    const auto grouped = groupSumSelected(symbols, tradeValues, selected);

    const std::map<std::string, double> orderedGroups(grouped.begin(), grouped.end());
    std::cout << "symbol SUM(price * volume)\n" << std::fixed << std::setprecision(2);
    for (const auto& [symbol, total] : orderedGroups) {
        std::cout << symbol << ' ' << total << '\n';
    }
}
