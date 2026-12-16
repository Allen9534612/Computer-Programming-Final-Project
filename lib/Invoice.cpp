#include "Invoice.hpp"

#include <utility>

#include "CsvCodec.hpp"

Invoice::Invoice(std::string item, std::string payer, std::string date, double amount)
    : item_(std::move(item)), payer_(std::move(payer)), date_(std::move(date)), amount_(amount) {}

std::string Invoice::toCsvLine() const {
    return CsvCodec::escape(item_) + "," + CsvCodec::escape(payer_) + "," +
           CsvCodec::escape(date_) + "," + CsvCodec::formatAmount(amount_);
}
