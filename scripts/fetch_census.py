"""Download Census ACS 1-year tables and building permits for the places I'd consider living.
ACS: table-based summary files on www2.census.gov (no API key needed).
Permits: Census Building Permits Survey, annual county files."""
import csv, io, os, subprocess

PLACES = {  # county FIPS -> (label, region)
    "34023": ("Middlesex County, NJ", "New Jersey"), "34017": ("Hudson County, NJ", "New Jersey"),
    "36061": ("Manhattan, NY", "New York City"), "36047": ("Brooklyn, NY", "New York City"), "36081": ("Queens, NY", "New York City"),
    "06075": ("San Francisco, CA", "Bay Area"), "06081": ("San Mateo County, CA", "Bay Area"),
    "06037": ("Los Angeles County, CA", "Los Angeles"),
}
TABLES = {  # table -> columns kept
    "b25001": ["E001"],                      # housing units
    "b25002": ["E001", "E002", "E003"],      # total, occupied, vacant
    "b25003": ["E002", "E003"],              # owner, renter occupied
    "b25004": ["E002", "E003"],              # vacant for rent, rented not occupied
    "b11001": ["E001"],                      # households
    "b01003": ["E001"],                      # population
    "b19013": ["E001"],                      # median household income
    "b25064": ["E001"],                      # median gross rent
    "b25077": ["E001"],                      # median home value
    "b25070": ["E001", "E007", "E008", "E009", "E010", "E011"],  # rent as % of income
}
YEARS = [2021, 2022, 2023, 2024, 2025]
os.makedirs("data/raw", exist_ok=True)

def get(url, path):
    if not os.path.exists(path):
        subprocess.run(["curl", "-s", "-L", "--http1.1", "--retry", "3", "-m", "180", "-o", path, url], check=True)
    return open(path, encoding="latin-1").read()

rows = []
for y in YEARS:
    for t, cols in TABLES.items():
        txt = get(f"https://www2.census.gov/programs-surveys/acs/summary_file/{y}/table-based-SF/data/1YRData/acsdt1y{y}-{t}.dat", f"data/raw/{t}_{y}.dat")
        rdr = csv.reader(io.StringIO(txt), delimiter="|")
        head = next(rdr)
        idx = {c: head.index(f"{t.upper()}_{c}") for c in cols}
        for r in rdr:
            g = r[0]
            fips = g[-5:] if g.startswith("0500000US") else ("US" if g == "0100000US" else None)
            if fips in PLACES or fips == "US":
                for c, i in idx.items():
                    rows.append((y, fips, f"{t}_{c}", r[i]))
with open("data/acs.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(["year", "fips", "var", "value"]); w.writerows(rows)

prow = []
for y in range(2015, 2026):
    txt = get(f"https://www2.census.gov/econ/bps/County/co{y}a.txt", f"data/raw/bps_{y}.txt")
    for r in csv.reader(io.StringIO(txt)):
        if len(r) > 17 and r[1].strip().isdigit():
            fips = r[1].strip().zfill(2) + r[2].strip().zfill(3)
            if fips in PLACES:
                units = sum(int(r[i] or 0) for i in (7, 10, 13, 16))
                multi = int(r[16] or 0)
                prow.append((y, fips, units, multi))
with open("data/permits.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(["year", "fips", "units", "units_5plus"]); w.writerows(prow)
with open("data/places.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(["fips", "label", "region"]); w.writerows([(k, *v) for k, v in PLACES.items()])
print(len(rows), "ACS values;", len(prow), "permit rows")
