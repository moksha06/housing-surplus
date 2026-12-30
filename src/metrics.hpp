#pragma once
// Housing metrics for one place, from Census ACS (stock, households, rents) and building permits (new supply).
#include <cmath>
#include <map>
#include <string>
#include <vector>

struct Acs { std::map<std::string, double> v; double get(const std::string& k) const { auto it = v.find(k); return it == v.end() ? NAN : it->second; } };

struct Metrics {
    double units = 0, households = 0, population = 0;
    double surplus = 0;            // new homes minus new households, first to last ACS year
    double surplus_per_1k = 0;     // per 1,000 households
    double units_per_100hh = 0;
    double vacancy = 0, rental_vacancy = 0;
    double rent = 0, income = 0, value = 0;
    double rent_to_income = 0;     // median rent x 12 / median household income
    double price_to_income = 0;
    double burdened = 0, severe = 0;   // renters paying 30%+ / 50%+ of income
    double rent_growth = 0, income_growth = 0;
    double permits_per_1k = 0;     // average new units permitted per year, per 1,000 residents
    double multi_share = 0;        // share of permitted units in 5+ unit buildings
    long permits_total = 0;
};

inline Metrics compute(const Acs& first, const Acs& last, const std::vector<std::pair<long, long>>& permits_recent) {
    Metrics m;
    m.units = last.get("b25001_E001");
    m.households = last.get("b11001_E001");
    m.population = last.get("b01003_E001");
    const double d_units = m.units - first.get("b25001_E001");
    const double d_hh = m.households - first.get("b11001_E001");
    m.surplus = d_units - d_hh;
    m.surplus_per_1k = 1000.0 * m.surplus / m.households;
    m.units_per_100hh = 100.0 * m.units / m.households;
    m.vacancy = last.get("b25002_E003") / last.get("b25002_E001");
    const double for_rent = last.get("b25004_E002"), rented = last.get("b25004_E003"), renters = last.get("b25003_E003");
    m.rental_vacancy = for_rent / (renters + for_rent + rented);
    m.rent = last.get("b25064_E001");
    m.income = last.get("b19013_E001");
    m.value = last.get("b25077_E001");
    m.rent_to_income = m.rent * 12.0 / m.income;
    m.price_to_income = m.value / m.income;
    const double computed = last.get("b25070_E001") - last.get("b25070_E011");   // drop "not computed"
    m.burdened = (last.get("b25070_E007") + last.get("b25070_E008") + last.get("b25070_E009") + last.get("b25070_E010")) / computed;
    m.severe = last.get("b25070_E010") / computed;
    m.rent_growth = m.rent / first.get("b25064_E001") - 1;
    m.income_growth = m.income / first.get("b19013_E001") - 1;
    long u = 0, multi = 0;
    for (auto& [a, b] : permits_recent) { u += a; multi += b; }
    m.permits_total = u;
    m.permits_per_1k = permits_recent.empty() ? 0 : 1000.0 * u / permits_recent.size() / m.population;
    m.multi_share = u ? double(multi) / u : 0;
    return m;
}

// Equal-weight score across places: z-score each factor (higher = better for a renter), average, scale 0-100.
struct Factor { std::string key, label; double (*get)(const Metrics&); bool higher_better; };

inline std::vector<Factor> factors() {
    return {
        {"afford", "Rent is affordable", [](const Metrics& m) { return m.rent_to_income; }, false},
        {"room", "Apartments available", [](const Metrics& m) { return m.rental_vacancy; }, true},
        {"supply", "Supply keeping up", [](const Metrics& m) { return m.surplus_per_1k; }, true},
        {"building", "Building new homes", [](const Metrics& m) { return m.permits_per_1k; }, true},
        {"burden", "Fewer renters stretched", [](const Metrics& m) { return m.severe; }, false},
    };
}

inline std::vector<std::map<std::string, double>> zscores(const std::vector<Metrics>& ms) {
    std::vector<std::map<std::string, double>> out(ms.size());
    for (auto& f : factors()) {
        double s = 0, s2 = 0;
        for (auto& m : ms) { const double x = f.get(m); s += x; s2 += x * x; }
        const double mean = s / ms.size(), sd = std::sqrt(std::max(s2 / ms.size() - mean * mean, 1e-12));
        for (size_t i = 0; i < ms.size(); ++i) {
            const double z = (f.get(ms[i]) - mean) / sd;
            out[i][f.key] = f.higher_better ? z : -z;
        }
    }
    return out;
}
