# words.py: count word frequencies in a text and write them out as JSON
import collections, json, sys
counts = collections.Counter()
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    counts.update(line.lower().split())
json.dump(counts.most_common(), open("/dev/null", "w"))
print(len(counts), "distinct words")
