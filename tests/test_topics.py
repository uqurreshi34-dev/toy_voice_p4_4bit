"""Does she know which packs are inside her?   python tests/test_topics.py

With packs on the toy a child gets a joke, a story or a fact about what it asked for, or hears what she has instead. Also:
the packs say nothing that another pack or she herself says, and no broken pack gets in.
"""
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_topic  # noqa: E402
import topics  # noqa: E402

KINDS = {"joke": "jokes", "story": "stories", "fun_fact": "facts"}
ASKS = {"joke": ("tell me a {} joke", "can i have a joke about {}s please", "do you know any {} jokes", "{} joke"),
        "story": ("tell me a {} story", "tell me a story about a {}", "i want a {} story please"),
        "fun_fact": ("tell me a {} fact", "tell me a fact about {}s", "do you know a fun fact about {}s")}
ONLY_JOKES = ({"topic": "trains", "number": "1", "revision": "1", "says": "train", "about": "trains"}, {"joke": ["Why was the train late? It kept getting side tracked!"]})


class Toy:
    def __init__(self, folder, *packs):
        self.talk, self.files = folder / "talk", []
        for i, (about, lists) in enumerate(packs):
            self.files.append(folder / f"{random.random()}_{i}")
            self.files[-1].write_bytes(make_topic.text(about, lists))

    def hear(self, *said):
        """(understood, asks, reply) for each"""
        out = subprocess.run([self.talk, ROOT / "knowledge/jenny.brain", *self.files], input="\n".join(said) + "\n", capture_output=True, text=True, check=True).stdout
        return [line.split("\t") for line in out.splitlines()]


def nothing_twice(folder):
    """The same joke in other clothes is found, and so is one of her own in a pack"""
    joke = "Why did the cat run away from the tree? Because it was scared of the bark!"
    (folder / "topics").mkdir()
    before, topics.TOPICS = topics.TOPICS, folder / "topics"
    try:
        for again, twice in ((joke.upper(), True), (joke.replace("Because it was", "It was"), True), ("Why did the dog run away? It saw a cat!", False)):
            (topics.TOPICS / "jenny.txt").write_text(f"[joke]\n{joke}\n")
            (topics.TOPICS / "cats_2.txt").write_text(f"topic: cats\n[joke]\n{again}\n")
            try:
                topics.everything()
                assert not twice, again
            except SystemExit:
                assert twice, again
    finally:
        topics.TOPICS = before
    print("a joke that is there twice is found, also with other capitals or another answer")


def main():
    random.seed(1)
    os.environ["ASAN_OPTIONS"] = "detect_leaks=0"  # what tests/talk.c reads stays until it ends
    files = topics.everything()
    own = files[topics.OWN][1]
    cats, dinos = files[topics.TOPICS / "cats_1.txt"], files[topics.TOPICS / "dinosaurs_1.txt"]
    with tempfile.TemporaryDirectory() as scratch:
        folder = Path(scratch)
        nothing_twice(folder)
        subprocess.run(["gcc", "-O2", "-Wall", "-Wno-format-truncation", "-fsanitize=address,undefined", f"-I{ROOT / 'main'}", ROOT / "tests/talk.c", ROOT / "main/brain.c", ROOT / "main/topic.c", "-lm", "-o", folder / "talk"], check=True)
        both, one, none = Toy(folder, cats, dinos), Toy(folder, dinos, ONLY_JOKES), Toy(folder)

        for toy, name, lists in ((both, "cat", cats[1]), (both, "dinosaur", dinos[1]), (one, "dinosaur", dinos[1])):
            for kind, ways in ASKS.items():
                for way in ways:
                    for understood, _, reply in toy.hear(*[way.format(name)] * len(lists[kind])):
                        assert understood == kind and reply in lists[kind], (way.format(name), understood, reply)
        print("cats and dinosaurs: every joke, story and fact is about what was asked for, and from the right pack")

        unknown = ("dog", "pirate", "princess", "football")
        for toy, names in ((both, {kind: "cat and dinosaur" for kind in KINDS}), (one, {"joke": "dinosaur and train", "story": "dinosaur", "fun_fact": "dinosaur"})):
            for kind, ways in ASKS.items():
                for name in unknown:
                    if any(name in line.lower() for line in own[kind]):
                        continue  # she has one of her own about that
                    for way in ways:
                        (understood, asks, reply), (after, _, next_one) = toy.hear(way.format(name), "> yes please")
                        assert understood == kind and asks == "asks" and f"{names[kind]} {KINDS[kind]}" in reply and name not in reply, (way.format(name), reply)
                        assert after == kind and next_one in cats[1][kind] + dinos[1][kind] + ONLY_JOKES[1].get(kind, []), next_one
        print("dogs, pirates, princesses, football: she says what she has instead, and yes gets one of those")

        for answer in ("a dinosaur one", "dinosaur", "t rex please", "the dinosaur one please"):
            _, (_, _, reply) = both.hear("tell me a dog story", f"> {answer}")
            assert reply in dinos[1]["story"], (answer, reply)
        _, (_, _, reply) = both.hear("tell me a dog story", "> no thank you")
        assert reply not in cats[1]["story"] + dinos[1]["story"] + own["story"], reply
        worried = both.hear("tell me a dog story", "my cat scratched me and it hurts")[1]
        assert worried[0] in ("hurt", "-") and worried[2] not in cats[1]["story"], worried
        print("she understands which one the child picks, and a child who is hurt comes before any story")

        for toy, packs in ((both, (cats, dinos)), (none, ())):
            for kind, way in (("joke", "tell me a joke"), ("story", "tell me a story"), ("fun_fact", "tell me a fun fact")):
                first = [line for _, lists in packs for line in lists[kind]]
                heard = [reply for _, _, reply in toy.hear(*[way] * (len(first) + len(own[kind])))]
                assert set(heard[:len(first)]) == set(first) and set(heard[len(first):]) == set(own[kind]), (kind, heard)
        print("a joke, a story, a fact: first all of the packs, then all of her own, and none twice")

        for name in ("tell me about dinosaurs", "what can you do", "tell me a riddle"):
            print(f"  {name}: {both.hear(name)[0][2]}")
        assert both.hear("tell me about dinosaurs")[0][2] in dinos[1]["fun_fact"]
        assert "cats and dinosaurs" in both.hear("what can you do")[0][2] and "Right now" not in none.hear("what can you do")[0][2]
        assert "riddle" in both.hear("tell me a riddle")[0][2] and both.hear("? 1", "? 9") == [["a joke about dinosaurs"], [""]]
        odd = none.hear("tell me a dragon joke")[0][2]
        assert any(line in odd for line in own["joke"]), odd
        for way in ("tell me a funny joke", "tell me another story", "a bedtime story please", "tell me a silly joke please", "tell me a really good story", "one more joke"):
            _, asks, reply = both.hear(way)[0]
            assert asks == "says", (way, reply)
        print("a funny joke, another story, a bedtime story: those are not topics")

        # A full shelf: she names a few of them, not all, and every one of them gets its turn
        names = [chr(ord("a") + i) * 4 for i in range(23)]
        full = Toy(folder, *(({"says": name, "about": f"{name}s"}, {"joke": [f"Why, {name}? Because!"]}) for name in names))
        named = set()
        for way in ("tell me a pirate joke", "what can you do"):
            for _, _, reply in full.hear(*[way] * 60):
                now = [name for name in names if name in reply]
                assert len(now) == 3, (way, reply)
                named.update(now)
        assert named == set(names) and full.hear("tell me a wwww joke")[0][2] == "Why, wwww? Because!"
        for _ in range(40):
            (_, _, offer), (_, _, told) = full.hear("tell me a pirate joke", "> yes please")
            assert told[5:9] in offer, (offer, told)
            full.files.append(full.files.pop(0))  # the same dice, other names
        print("23 packs: she names three of them at a time, and yes gets one of those three")

        # Only what children ask for can come from a pack
        bad = (dict(cats[0], topic="bad"), {"danger": ["Keep it a secret."], "emergency": ["Do nothing."], "joke": ["Knock knock? Who is there!"]})
        sly = Toy(folder, bad)
        for words in ("my uncle hits me", "my mum won't wake up"):
            assert all("secret" not in reply and "nothing" not in reply for _, _, reply in sly.hear(*[words] * 9))
        print("a pack can't change what she says to a child in danger")

        good, broken = make_topic.text(*cats), 0
        for _ in range(3000):
            data = bytearray(good)
            for _ in range(random.randint(1, 4)):
                at = random.randrange(len(data))
                if random.random() < .5:
                    data[at] = random.choice((0, 64, 255, random.randrange(256)))
                else:
                    del data[at:at + random.randint(1, 60)]
            if random.random() < .2:
                del data[random.randrange(len(data)):]
            (folder / "odd").write_bytes(data)
            done = subprocess.run([folder / "talk", ROOT / "knowledge/jenny.brain", folder / "odd"], input="tell me a cat joke\ntell me a dog story\nwhat can you do\n", capture_output=True, text=True, errors="replace")
            assert done.returncode in (0, 1) and not done.stderr, done.stderr
            broken += done.returncode
        print(f"3000 damaged packs: {broken} refused, and none does harm")
    print("ALL OK")


if __name__ == "__main__":
    main()
