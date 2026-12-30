// A deliberately slow program to practise profiling on: total sales per customer.
//   sales_report 0   the first version (add a number to repeat it: sales_report 1 100)
//   sales_report 1   customers found with a hash map
//   sales_report 2   ... and numbers parsed with std::from_chars
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "check.hpp"

struct Customer {
  std::string name;
  long total = 0;
};

struct Sale {
  std::string customer;
  long amount = 0;
};

// The input: lines such as "customer-001234,57".
std::vector<std::string> make_input(int lines, int customers) {
  std::mt19937 rng(1);
  std::uniform_int_distribution<int> who(0, customers - 1), amount(1, 100);
  std::vector<std::string> input;
  char buf[64];
  for (int i = 0; i < lines; ++i) {
    std::snprintf(buf, sizeof buf, "customer-%06d,%d", who(rng), amount(rng));
    input.emplace_back(buf);
  }
  return input;
}

Sale parse_with_stream(const std::string& line) {
  std::istringstream in(line);
  Sale sale;
  std::getline(in, sale.customer, ',');
  in >> sale.amount;
  return sale;
}

Sale parse_with_from_chars(const std::string& line) {
  const std::size_t comma = line.find(',');
  Sale sale{line.substr(0, comma)};
  std::from_chars(line.data() + comma + 1, line.data() + line.size(), sale.amount);
  return sale;
}

Customer& find_by_scan(std::vector<Customer>& customers, const std::string& name) {
  for (Customer& c : customers) {
    if (c.name == name) return c;
  }
  return customers.emplace_back(Customer{name});
}

Customer& find_by_hash(std::unordered_map<std::string, Customer>& customers,
                       const std::string& name) {
  return customers.try_emplace(name, Customer{name}).first->second;
}

long report_v0(const std::vector<std::string>& input) {
  std::vector<Customer> customers;
  for (const std::string& line : input) {
    const Sale sale = parse_with_stream(line);
    find_by_scan(customers, sale.customer).total += sale.amount;
  }
  long total = 0;
  for (const Customer& c : customers) total += c.total;
  return total;
}

template <class Parse>
long report_with_hash(const std::vector<std::string>& input, Parse parse) {
  std::unordered_map<std::string, Customer> customers;
  for (const std::string& line : input) {
    const Sale sale = parse(line);
    find_by_hash(customers, sale.customer).total += sale.amount;
  }
  long total = 0;
  for (const auto& [name, c] : customers) total += c.total;
  return total;
}
long report_v1(const std::vector<std::string>& input) {
  return report_with_hash(input, parse_with_stream);
}
long report_v2(const std::vector<std::string>& input) {
  return report_with_hash(input, parse_with_from_chars);
}

int main(int argc, char** argv) {
  const int version = argc > 1 ? std::atoi(argv[1]) : -1;
  if (version == -1) {  // no argument: a quick self-check for ctest
    const auto input = make_input(2'000, 100);
    CHECK(report_v0(input) == report_v1(input));
    CHECK(report_v0(input) == report_v2(input));
    return 0;
  }
  const int passes = argc > 2 ? std::atoi(argv[2]) : 1;
  const auto input = make_input(500'000, 5'000);
  const auto report = version == 0 ? report_v0 : version == 1 ? report_v1 : report_v2;

  long total = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < passes; ++i) total = report(input);
  const std::chrono::duration<double, std::milli> ms = std::chrono::steady_clock::now() - start;
  std::printf("version %d: total %ld, %.0f ms per report\n", version, total, ms.count() / passes);
}
