#!/usr/bin/env python3
"""Download every paper Magic card released on or before the Urza's Saga
release date (1998-10-12) from Scryfall, keeping only gameplay fields
(no images / art). Output: tools/data/cards_1998.json"""
import json, time, urllib.request, urllib.parse, os

CUTOFF = "1998-10-12"
QUERY = f"date<={CUTOFF} game:paper -is:funny"
FIELDS = ["name", "mana_cost", "cmc", "type_line", "oracle_text", "power",
          "toughness", "colors", "color_identity", "rarity", "set", "keywords",
          "released_at", "layout"]
HEADERS = {"User-Agent": "DuelDays98Builder/0.1", "Accept": "application/json"}

def get(url):
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)

def main():
    url = "https://api.scryfall.com/cards/search?" + urllib.parse.urlencode(
        {"q": QUERY, "unique": "cards", "order": "name"})
    cards = []
    while url:
        page = get(url)
        for c in page["data"]:
            cards.append({k: c.get(k) for k in FIELDS})
        url = page.get("next_page")
        time.sleep(0.12)
    out = os.path.join(os.path.dirname(__file__), "data", "cards_1998.json")
    with open(out, "w") as f:
        json.dump(cards, f, indent=0, sort_keys=True)
    print(len(cards), "cards ->", out)

if __name__ == "__main__":
    main()
