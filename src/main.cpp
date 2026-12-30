// Reads data/{acs,permits,places}.csv, writes output/housing.json.
// ./housing --selftest checks the metric math on a tiny made-up place.
#include "metrics.hpp"
#include <cassert>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>

static std::vector<std::vector<std::string>> read_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("missing " + path + " (run scripts/fetch_census.py)");
    std::vector<std::vector<std::string>> rows; std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> r; std::string cell; bool q = false;
        for (char c : line) {                       // handles "quoted, cells"
            if (c == '"') q = !q;
            else if (c == ',' && !q) { r.push_back(cell); cell.clear(); }
            else cell += c;
        }
        r.push_back(cell);
        rows.push_back(r);
    }
    return rows;
}

static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '"') o += '\\'; o += c; } return o; }
static std::string num(double x, int p = 4) { if (!std::isfinite(x)) return "null"; std::ostringstream o; o << std::setprecision(p) << std::fixed << x; return o.str(); }

static int selftest() {
    Acs a, b;
    a.v = {{"b25001_E001", 1000}, {"b11001_E001", 950}, {"b25064_E001", 1000}, {"b19013_E001", 60000}};
    b.v = {{"b25001_E001", 1100}, {"b11001_E001", 1000}, {"b01003_E001", 2500}, {"b25002_E001", 1100}, {"b25002_E003", 100},
           {"b25003_E003", 500}, {"b25004_E002", 20}, {"b25004_E003", 5}, {"b25064_E001", 1500}, {"b19013_E001", 72000},
           {"b25077_E001", 360000}, {"b25070_E001", 500}, {"b25070_E007", 50}, {"b25070_E008", 40}, {"b25070_E009", 30},
           {"b25070_E010", 80}, {"b25070_E011", 0}};
    Metrics m = compute(a, b, {{30, 10}, {20, 10}});
    assert(m.surplus == 50);                                   // +100 homes, +50 households
    assert(std::abs(m.rent_to_income - 0.25) < 1e-12);         // 1500*12 / 72000
    assert(std::abs(m.rental_vacancy - 20.0 / 525) < 1e-12);
    assert(std::abs(m.burdened - 0.40) < 1e-12 && std::abs(m.severe - 0.16) < 1e-12);
    assert(std::abs(m.permits_per_1k - 10.0) < 1e-12);         // 25 units a year / 2,500 people
    assert(std::abs(m.rent_growth - 0.5) < 1e-12 && std::abs(m.multi_share - 0.4) < 1e-12);
    std::cout << "selftest passed\n";
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--selftest") return selftest();
    std::map<std::string, std::pair<std::string, std::string>> places;
    std::vector<std::string> order;
    for (auto& r : read_csv("data/places.csv")) { places[r[0]] = {r[1], r[2]}; order.push_back(r[0]); }
    std::map<std::string, std::map<int, Acs>> acs; std::set<int> years;
    for (auto& r : read_csv("data/acs.csv")) { const int y = std::stoi(r[0]); years.insert(y); acs[r[1]][y].v[r[2]] = std::stod(r[3]); }
    std::map<std::string, std::map<int, std::pair<long, long>>> permits;
    for (auto& r : read_csv("data/permits.csv")) permits[r[1]][std::stoi(r[0])] = {std::stol(r[2]), std::stol(r[3])};
    // Start at 2022: the 2021 survey caught households at pandemic lows (Manhattan rebounded 9% the next year)
    const int y1 = *years.rbegin(), y0 = years.count(2022) ? 2022 : *years.begin();

    std::vector<Metrics> ms;
    std::vector<std::pair<int, double>> jumps;
    for (auto& f : order) {
        std::vector<std::pair<long, long>> recent;
        for (int y = y0; y <= y1; ++y) if (permits[f].count(y)) recent.push_back(permits[f][y]);
        Metrics m = compute(acs[f][y0], acs[f][y1], recent);
        // Rental vacancy is noisy and sometimes withheld by Census: average the last 3 years that have it
        double rv = 0; int n = 0;
        for (int y = y1; y > y1 - 3; --y) {
            const Acs& a = acs[f][y];
            const double fr = a.get("b25004_E002"), rn = a.get("b25004_E003"), rt = a.get("b25003_E003");
            if (std::isfinite(fr) && std::isfinite(rn) && std::isfinite(rt)) { rv += fr / (rt + fr + rn); ++n; }
        }
        m.rental_vacancy = n ? rv / n : NAN;
        ms.push_back(m);
        // flag one-year household jumps over 4%: usually a survey re-benchmark, not real moves
        int jump = 0; double worst = 0;
        for (int y = y0 + 1; y <= y1; ++y) {
            const double a = acs[f][y - 1].get("b11001_E001"), b = acs[f][y].get("b11001_E001"), c = std::abs(b / a - 1);
            if (c > 0.04 && c > worst) { worst = c; jump = y; }
        }
        jumps.push_back({jump, worst});
    }
    const auto z = zscores(ms);
    std::vector<double> score(ms.size());
    double lo = 1e9, hi = -1e9;
    for (size_t i = 0; i < ms.size(); ++i) { double s = 0; for (auto& [k, v] : z[i]) s += v; score[i] = s / z[i].size(); lo = std::min(lo, score[i]); hi = std::max(hi, score[i]); }

    std::ofstream o("output/housing.json");
    o << "{\"years\":[" << y0 << "," << y1 << "],\"factors\":[";
    auto fs = factors();
    for (size_t i = 0; i < fs.size(); ++i) o << (i ? "," : "") << "{\"key\":\"" << fs[i].key << "\",\"label\":\"" << fs[i].label << "\"}";
    o << "],\"places\":[";
    for (size_t i = 0; i < ms.size(); ++i) {
        const auto& m = ms[i]; const auto& f = order[i];
        o << (i ? "," : "") << "\n{\"fips\":\"" << f << "\",\"label\":\"" << esc(places[f].first) << "\",\"region\":\"" << esc(places[f].second) << "\""
          << ",\"units\":" << num(m.units, 0) << ",\"households\":" << num(m.households, 0) << ",\"population\":" << num(m.population, 0)
          << ",\"surplus\":" << num(m.surplus, 0) << ",\"surplus_per_1k\":" << num(m.surplus_per_1k, 2) << ",\"units_per_100hh\":" << num(m.units_per_100hh, 2)
          << ",\"vacancy\":" << num(m.vacancy) << ",\"rental_vacancy\":" << num(m.rental_vacancy)
          << ",\"rent\":" << num(m.rent, 0) << ",\"income\":" << num(m.income, 0) << ",\"value\":" << num(m.value, 0)
          << ",\"rent_to_income\":" << num(m.rent_to_income) << ",\"price_to_income\":" << num(m.price_to_income, 2)
          << ",\"burdened\":" << num(m.burdened) << ",\"severe\":" << num(m.severe)
          << ",\"rent_growth\":" << num(m.rent_growth) << ",\"income_growth\":" << num(m.income_growth)
          << ",\"permits_per_1k\":" << num(m.permits_per_1k, 2) << ",\"multi_share\":" << num(m.multi_share) << ",\"permits_total\":" << m.permits_total
          << ",\"hh_jump_year\":" << jumps[i].first << ",\"hh_jump\":" << num(jumps[i].second) << ",\"score\":" << num(100 * (score[i] - lo) / (hi - lo), 1) << ",\"z\":{";
        bool first = true; for (auto& [k, v] : z[i]) { o << (first ? "" : ",") << "\"" << k << "\":" << num(v, 3); first = false; }
        o << "},\"permits\":{";
        first = true; for (auto& [y, p] : permits[f]) { o << (first ? "" : ",") << "\"" << y << "\":" << p.first; first = false; }
        o << "},\"rent_by_year\":{";
        first = true; for (auto& [y, a] : acs[f]) { o << (first ? "" : ",") << "\"" << y << "\":" << num(a.get("b25064_E001"), 0); first = false; }
        o << "}}";
    }
    o << "],\"us\":{\"rent\":" << num(acs["US"][y1].get("b25064_E001"), 0) << ",\"income\":" << num(acs["US"][y1].get("b19013_E001"), 0)
      << ",\"rent_to_income\":" << num(acs["US"][y1].get("b25064_E001") * 12 / acs["US"][y1].get("b19013_E001")) << "}}\n";
    std::cout << "Wrote output/housing.json for " << ms.size() << " places, " << y0 << "-" << y1 << "\n";
    for (size_t i = 0; i < ms.size(); ++i)
        std::cout << std::left << std::setw(24) << places[order[i]].first << " score " << std::setw(6) << num(100 * (score[i] - lo) / (hi - lo), 0)
                  << " surplus/1k " << std::setw(8) << num(ms[i].surplus_per_1k, 1) << " rent/inc " << std::setw(7) << num(ms[i].rent_to_income, 3)
                  << " rentvac " << std::setw(7) << num(ms[i].rental_vacancy, 3) << " permits/1k " << std::setw(6) << num(ms[i].permits_per_1k, 1)
                  << " severe " << num(ms[i].severe, 3) << " rent " << num(ms[i].rent, 0) << "\n";
}
