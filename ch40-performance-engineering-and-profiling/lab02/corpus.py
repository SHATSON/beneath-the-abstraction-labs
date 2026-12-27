# corpus.py - Lab 2: about 200 MB of text, 2.5 million lines of 12 random "words";
# every 100,000th line also contains the word "needle"
import random
random.seed(1)
words = ["".join(random.choice("abcdefghijklmnopqrstuvwxyz") for _ in range(random.randint(2, 10))) for _ in range(50000)]
with open("corpus.txt", "w") as f:
    for i in range(2_500_000):
        line = " ".join(random.choices(words, k=12))
        if i % 100_000 == 7: line += " needle"
        f.write(line + "\n")
