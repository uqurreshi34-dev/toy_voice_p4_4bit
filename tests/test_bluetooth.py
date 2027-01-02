"""Can only a phone that knows the secret on the sticker talk to the toy?   python tests/test_bluetooth.py ESP_IDF MBEDTLS_FOLDER

The toy is its own code with Espressif's security (tests/test_bluetooth.c). The phone is Espressif's own tool for a computer
(esp_prov), so the two sides were not written by the same people.
ESP_IDF: ESP-IDF v5.5.7, of which this needs components/protocomm, components/protobuf-c, components/wifi_provisioning and tools/esp_prov.
MBEDTLS_FOLDER: the source of Mbed TLS 3.6, built (make lib).
"""
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric import ec

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_key  # noqa: E402
import make_sticker as ms  # noqa: E402
import make_topic  # noqa: E402
import topics  # noqa: E402

PACKS, TAKE, REMOVE, FINISH, MORE = range(1, 6)  # update/main/receive.h
YES, NO, GO_ON = range(3)
PIECE = 480 - 5


def build(scratch, idf, tls, key):
    talk = idf / "components/protocomm"
    numbers = ",".join(map(str, make_key.public_half(key)))
    (scratch / "key.c").write_text(f"const struct {{ unsigned char key[65], end[1]; }} both asm(\"_binary_update_key_bin_start\") = {{{{{numbers}}}, {{0}}}};\n"
                                   "asm(\".globl _binary_update_key_bin_end\\n.set _binary_update_key_bin_end, _binary_update_key_bin_start + 65\");\n")
    (scratch / "safe.h").write_text("#include <sys/queue.h>\n#define SLIST_FOREACH_SAFE(a, head, field, next) for ((a) = SLIST_FIRST(head); (a) && ((next) = SLIST_NEXT(a, field), 1); (a) = (next))\n")
    ours = ["tests/test_bluetooth.c", "update/main/receive.c", "update/main/label.c", "main/shelf.c", "main/topic.c", "main/packs.c"]
    theirs = ["src/common/protocomm.c", "src/security/security2.c", "src/crypto/srp6a/esp_srp.c", "src/crypto/srp6a/esp_srp_mpi.c",
              *(f"proto-c/{name}.pb-c.c" for name in ("constants", "sec0", "sec1", "sec2", "session"))]
    folders = [ROOT / "tests/update", ROOT / "main", ROOT / "update/main", tls / "include", idf / "components/protobuf-c/protobuf-c",
               *(talk / name for name in ("include/common", "include/crypto/srp6a", "include/security", "include/transports", "src/common", "src/crypto/srp6a", "proto-c"))]
    subprocess.run(["gcc", "-g", "-O1", "-D_GNU_SOURCE", "-DCONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_2=1", "-include", "stdio.h", "-include", "stdlib.h", "-include", "string.h",
                    "-include", scratch / "safe.h", "-include", "esp_random.h", "-fsanitize=address,undefined", "-fno-sanitize=alignment,shift", "-fno-sanitize-recover=undefined",  # both harmless, in Espressif's security2.c and in protobuf-c
                    *(f"-I{folder}" for folder in folders), *(ROOT / file for file in ours), *(talk / file for file in theirs),
                    idf / "components/protobuf-c/protobuf-c/protobuf-c/protobuf-c.c", scratch / "key.c", tls / "library/libmbedcrypto.a", "-lz", "-lm", "-o", scratch / "toy"], check=True)
    return scratch / "toy"


class Toy:
    def __init__(self, program, label):
        self.run = subprocess.Popen([program, label], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1, env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0:allocator_may_return_null=1"})

    def do(self, line):
        self.run.stdin.write(line + "\n")
        answer = self.run.stdout.readline().strip()
        assert answer, "the toy crashed"
        return answer

    def write(self, name, data):
        """Her answer, or None when she does not take it"""
        answer = self.do(f"{name} {data.hex()}")
        return None if answer == "no" else bytes.fromhex(answer[1:])

    def state(self):
        return tuple(word == "1" for word in self.do("state").split())


class Phone:
    def __init__(self, toy, secret, user=ms.USER):
        from security.security2 import Security2
        self.toy, self.sent = toy, []
        self.first = b""
        while len(self.first) < 384:  # Espressif's tool leaves out zeros in front, and then the toy refuses. Our app does not
            self.safe = Security2(1, user, secret, False)
            self.first = self.safe.security2_session(None).encode("latin-1")

    def prove(self):
        """False when the toy or the phone does not trust the other"""
        request = self.first
        while request is not None:
            answer = self.say("prov-session", request)
            if answer is None:
                return False
            try:
                request = self.safe.security2_session(answer.decode("latin-1"))
            except RuntimeError:
                return False
            request = request and request.encode("latin-1")
        return True

    def say(self, name, data):
        self.sent.append((name, data))
        return self.toy.write(name, data)

    def piece(self, what, size, at, data=b""):
        answer = self.say("jenny", self.safe.encrypt_data(struct.pack("<BHH", what, size, at) + data))
        return None if answer is None else self.safe.decrypt_data(answer)

    def ask(self, what, data=b""):
        """(how it went, her words)"""
        at = 0
        while True:
            answer = self.piece(what, len(data), at, data[at:at + PIECE])
            at += PIECE
            if answer[0] != GO_ON:
                break
        size, words = struct.unpack_from("<H", answer, 1)[0], answer[5:]
        while len(words) < size:
            words += self.piece(MORE, 0, len(words))[5:]
        return answer[0], words.decode()


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    idf, tls = (Path(arg).resolve() for arg in sys.argv[1:])
    os.environ["IDF_PATH"] = str(idf)
    os.environ["PROTOCOL_BUFFERS_PYTHON_IMPLEMENTATION"] = "python"
    sys.path.insert(0, str(idf / "tools/esp_prov"))
    import proto
    key = ec.generate_private_key(ec.SECP256R1())
    (about, lists) = topics.everything()[topics.TOPICS / "cats_1.txt"]
    cats = make_topic.sign(about, lists, key)
    many = [make_topic.sign({"topic": "abcdefghijklmn" + chr(ord("a") + i), "number": "65535", "revision": "65535", "says": f"thing {chr(ord('a') + i)}", "about": f"things {chr(ord('a') + i)}"},
                            {"joke": [f"Why, {i}? Because {i}!"]}, key) for i in range(22)]
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        program = build(scratch, idf, tls, key)
        name, secret = ms.new_label()
        label = scratch / "label.bin"
        label.write_bytes(ms.pack(name, secret))

        toy = Toy(program, label)
        for _ in range(10):
            phone = Phone(toy, secret)
            assert toy.do("come") == "here" and phone.prove() and toy.state()[0]
            assert phone.ask(PACKS) == (YES, "room 23\n")
            toy.do("go")
            assert not toy.state()[0]
        print("the right secret: 10 times in")

        toy.do("come")
        phone = Phone(toy, secret)
        assert phone.prove() and phone.ask(TAKE, cats) == (YES, "") and all(phone.ask(TAKE, pack)[0] == YES for pack in many)
        how, words = phone.ask(PACKS)
        assert how == YES and len(words) > PIECE and words.count("\n") == 24 and "cats 1 " in words and words.endswith("room 0\n")
        spoiled = cats[:-9] + bytes([cats[-9] ^ 1]) + cats[-8:]
        assert phone.ask(TAKE, spoiled)[0] == NO and phone.ask(TAKE, make_topic.sign(about, lists, ec.generate_private_key(ec.SECP256R1())))[0] == NO
        assert phone.ask(REMOVE, b"cats")[0] == YES and "cats" not in phone.ask(PACKS)[1]
        assert toy.state() == (True, False, True, False) and phone.ask(FINISH) == (YES, "") and toy.state()[3]
        print("23 packs in, her long list back, one off, two bad ones refused, and done")

        toy = Toy(program, label)
        toy.do("come")
        good = Phone(toy, secret)
        assert good.prove() and good.ask(PACKS)[0] == YES and good.ask(REMOVE, b"cats")[0] == YES
        toy.do("go")
        for wanted in (False, True):  # the same phone's words again, heard by somebody else: as they were, and after a new start
            assert toy.do("come") == "here"
            took = [toy.write(*words) is not None for words in good.sent]
            assert took == [True] + [False] * (len(took) - 1) and not toy.state()[0]
            toy.do("go")
        print("what somebody else recorded is worth nothing")

        toy = Toy(program, label)
        for i in range(5):
            assert not toy.state()[1]
            assert toy.do("come") == "here" and not Phone(toy, ms.new_label()[1]).prove()
            assert toy.do("wait 0") == "gone" and not toy.state()[0]
        assert toy.state()[1]
        print("a wrong secret: sent away each time, and after 5 she has enough")

        toy = Toy(program, label)
        session = proto.session_pb2.SessionData
        for what in range(7):
            assert toy.write("jenny", bytes([what, 0, 0, 0, 0])) is None and toy.write("jenny", os.urandom(21 + what)) is None
            toy.do("come")
            assert toy.write("jenny", bytes([what, 0, 0, 0, 0])) is None and toy.write("jenny", bytes(40)) is None
            toy.do("go")
        for public in (0, ms.PRIME):  # with these, somebody who knows nothing would know the key
            toy.do("come")
            first = session(sec_ver=2)
            first.sec2.sc0.client_username, first.sec2.sc0.client_pubkey = b"jenny", public.to_bytes(384, "big")
            assert toy.write("prov-session", first.SerializeToString()) is None
            toy.do("go")
        older = [session(sec_ver=0), session(sec_ver=1)]
        older[0].sec0.msg, older[1].sec1.sc0.client_pubkey = 0, os.urandom(32)
        toy.do("come")
        assert all(toy.write("prov-session", words.SerializeToString()) is None for words in older) and not toy.state()[0]
        assert toy.write("proto-ver", b"?") == b"1"
        assert toy.do("wait 19") == "here" and toy.do("wait 2") == "gone"
        print("nothing without a proof: no words, no trick numbers, no older kind of security, and not longer than 20 seconds")

        toy.do("come")
        phone = Phone(toy, secret)
        assert phone.prove()
        words = phone.safe.encrypt_data(struct.pack("<BHH", PACKS, 0, 0))
        for bit in range(len(words) * 8):
            changed = bytearray(words)
            changed[bit // 8] ^= 1 << bit % 8
            assert toy.write("jenny", bytes(changed)) is None
        assert toy.write("jenny", words[:-1]) is None and toy.write("jenny", words[:5]) is None and toy.write("jenny", words)
        assert toy.write("jenny", words) is None
        print("one bit changed on the way, or said twice: refused")

        other = scratch / "other.bin"  # somebody builds a toy that says it is this one
        other.write_bytes(ms.pack(name, ms.new_label()[1]))
        fake = Toy(program, other)
        fake.do("come")
        assert not Phone(fake, secret).prove()
        phone = Phone(toy, secret)
        toy.do("come")
        phone.prove()
        toy.do("go")
        starts = [data for name, data in phone.sent if name == "prov-session"]
        for i in range(6000):
            toy.do("come")
            noise = bytearray(starts[i % 2] if i % 3 else os.urandom(1 + i % 500))
            for _ in range(1 + i % 4):
                noise[int.from_bytes(os.urandom(2), "big") % min(len(noise), 16 if i % 2 else 512)] = os.urandom(1)[0]
            toy.write("prov-session", bytes(noise[:1 + int.from_bytes(os.urandom(2), "big") % len(noise)] if i % 5 == 0 else noise))
            if i % 7 == 0:
                toy.do("go")
        assert not toy.state()[0]
        print("a false toy is found out, and noise does no harm\nALL OK")


if __name__ == "__main__":
    main()
