"""Console login, run and push against a fake board on a pty. Run: python3 test_board_bootstrap.py"""
import base64, hashlib, os, pty, re, threading
import board_bootstrap as bb


def fake_board(master, state):
    """Just enough shell: login prompt, '$ ' prompt, heredoc capture, md5sum, '@@rc@@' markers."""
    def out(s): os.write(master, s.encode())
    buf, phase, heredoc, b64 = "", "user", False, []
    out("\nubuntu login: ")
    while True:
        try:
            chunk = os.read(master, 4096).decode()
        except OSError:
            return
        buf += chunk
        while "\n" in buf:
            line, buf = buf.split("\n", 1)
            line = line.strip("\r")
            if phase == "user" and not line:
                out("ubuntu login: ")      # getty re-prompts on an empty name
            elif phase == "user":
                phase = "pass"; out("Password: ")
            elif phase == "pass":
                state["password"] = line; phase = "sh"; out("$ ")
            elif heredoc:
                if line == "EOFX":
                    heredoc = False; out("$ ")
                else:
                    b64.append(line)
            elif line.startswith("cat >>"):
                heredoc = True
            else:
                if line.startswith("base64 -d"):
                    state["md5"] = hashlib.md5(base64.b64decode("".join(b64))).hexdigest()
                    out(f"{'0' * 32 if state.get('corrupt') else state['md5']}  /tmp/x.tgz\n")
                if re.search(r'echo "@@\$\?@@"', line):
                    out("@@0@@\n")
                out("$ ")


def test_login_run_push():
    master, slave = pty.openpty()
    state = {}
    threading.Thread(target=fake_board, args=(master, state), daemon=True).start()
    c = bb.Console(os.ttyname(slave))
    c.login("terasic", "s3cret")
    assert state["password"] == "s3cret"
    assert c.run("true")[0] == 0
    data = os.urandom(10_000)
    c.push(data, "/tmp/x.tgz")
    assert state["md5"] == hashlib.md5(data).hexdigest()
    print("ok: test_login_run_push")


def test_push_detects_corruption():
    master, slave = pty.openpty()
    threading.Thread(target=fake_board, args=(master, {"corrupt": True}), daemon=True).start()
    c = bb.Console(os.ttyname(slave))
    c.login("terasic", "x")
    try:
        c.push(b"hello", "/tmp/x.tgz")
    except RuntimeError as e:
        assert "md5 mismatch" in str(e)
        print("ok: test_push_detects_corruption")
    else:
        raise AssertionError("corruption not detected")


if __name__ == "__main__":
    test_login_run_push()
    test_push_detects_corruption()
