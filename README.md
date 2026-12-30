# Where I'd live 🌳🏠

**Housing supply and rent in New Jersey, New York City, the Bay Area and Los Angeles**, scored for someone deciding where to rent. The C++ engine reads Census data, measures whether new homes are keeping up with new households, and ranks eight places. The page lets you set your salary and what matters to you.

![Where I'd live](output/where_id_live_preview.png)

> **Why I built this.** I'm deciding where to live next, and "it's expensive everywhere" isn't an answer. I wanted to see which places are actually building enough, where I'd find an apartment, and what share of my paycheck rent would take.

## What I found (2022 to 2025, with equal weights and a $95k salary)

| Place | Typical rent | Of $95k | Apartments open | New homes minus new households | Permits per 1,000 residents a year |
|---|---|---|---|---|---|
| Hudson County, NJ | $2,078 | 26% | 4.0% | +7,535 | 6.8 |
| San Mateo County, CA | $3,022 | 38% | 8.5% | -5,516 | 2.2 |
| San Francisco, CA | $2,508 | 32% | 5.4% | -10,313 | 1.6 |
| Brooklyn, NY | $1,877 | 24% | 3.3% | +72,017 | 4.3 |
| Middlesex County, NJ | $2,104 | 27% | 2.2% | -698 | 2.3 |
| Manhattan, NY | $2,387 | 30% | 4.5% | -8,370 | 2.2 |
| Los Angeles County, CA | $2,064 | 26% | 3.9% | +18,068 | 2.4 |
| Queens, NY | $1,994 | 25% | 2.3% | -1,899 | 2.5 |

- **Hudson County, NJ (Jersey City, Hoboken) is building far more than anywhere else.** It permits 6.8 new units a year per 1,000 residents, about three times most of the others, and it added more homes than households. Building didn't make it cheap, though: rents still rose 20%, just slower than local incomes (+23%).
- **San Francisco and San Mateo look affordable only if you earn local Bay Area pay.** Against a fixed salary they're the priciest, though they have the most open apartments.
- **Manhattan and San Francisco fell behind.** More households arrived than homes were added.
- **Middlesex County, NJ** had the fastest rent growth of the eight (+26%, against +17% for income), and it's the hardest to find an open apartment in (2.2% rental vacancy). It's barely building: new homes slightly trail new households.

The toggle switches affordability between my salary and local incomes, and the ranking changes a lot. That's the point: "affordable" depends on whose paycheck you're measuring against.

## How it works

```
scripts/fetch_census.py  ACS 1-year tables (bulk files, no API key) + building permits, for 8 counties
src/metrics.hpp          the metrics and the scoring
src/main.cpp             reads the CSVs, writes output/housing.json; ./housing --selftest checks the math
scripts/build_page.py    -> output/where_id_live.html
```

| Measure | From |
|---|---|
| New homes minus new households | ACS housing units (B25001) and households (B11001), 2022 to 2025 |
| Apartments open | rental vacancy, ACS B25004 and B25003, averaged over the last 3 years |
| Rent is affordable | median gross rent (B25064) vs your salary, or vs median household income (B19013) |
| Fewer renters stretched | share paying 50%+ of income on rent (B25070) |
| Building new homes | Census Building Permits Survey, units per 1,000 residents per year |

Each factor is turned into a z-score across the eight places. The score is a weighted average, scaled so the best place is 100.

**Data honesty.** ACS is a survey with margins of error. I start in 2022 because the 2021 survey caught households at pandemic lows: Manhattan "gained" 66,000 households in one year. Any place whose household count jumps more than 4% in a single year gets a warning. Brooklyn's 2024 drop of 49,000 looks like a Census revision, not people leaving. Census also withheld Middlesex's 2025 vacancy table because the sample was too small, which is one reason vacancy is averaged.

## Run it

```bash
python3 scripts/fetch_census.py
cmake -S . -B build && cmake --build build
./build/housing --selftest && ./build/housing
python3 scripts/build_page.py
```

## Next

- Add commute time to my office, and one-bedroom rents (ACS B25031)
- More NJ counties: Mercer, Somerset, Essex
- Use Zillow's rent index for monthly, more current rents
