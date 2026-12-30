"""output/housing.json + web/template.html -> output/where_id_live.html"""
d = open("output/housing.json").read()
open("output/where_id_live.html", "w").write(open("web/template.html").read().replace("__DATA__", d))
print("Wrote output/where_id_live.html")
