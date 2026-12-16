#include "Invoice.hpp"

#include <utility>

#include "CsvCodec.hpp"

Invoice::Invoice(std::string date, std::string item, double amount)
    : date_(std::move(date)), item_(std::move(item)), amount_(amount) {}

std::string Invoice::toCsvLine() const {
    return CsvCodec::escape(date_) + "," + CsvCodec::escape(item_) + "," +
           CsvCodec::formatAmount(amount_);
}
