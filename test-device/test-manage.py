#!/usr/bin/env python3
from pathlib import Path
import contextlib
import io
import json
import os
import struct
import tempfile
import unittest
from unittest.mock import patch
import manage as m


class LibraryTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        cwd = Path.cwd()
        self.addCleanup(os.chdir, cwd)
        os.chdir(temp.name)
        m.ROOT = Path.cwd().resolve()
        m.LEGACY = m.ROOT/"legacy"
        m.INSTALLER = m.ROOT/"peel-cia"
        self.key = "0123456789abcdef"
        self.title = "0004000000123400"
        Path("VERSION").write_text("0.1.5-dev")
        out = contextlib.redirect_stdout(io.StringIO())
        self.text = out.__enter__()
        self.addCleanup(out.__exit__, None, None, None)

    def action(self, op, slot=0):
        m.save_action(op,self.title,self.key,slot)

    def test_vault_history_and_copy(self):
        live, vault, _ = m.save_target(self.title, self.key, 0)
        data = live/"00000001"/"chapter"
        data.parent.mkdir(parents=True)
        data.write_bytes(b"first")
        self.action("auto-save")
        self.assertFalse(vault.exists())
        self.action("backup")
        manual = (vault/"latest").read_text()
        self.action("auto-toggle")
        for n in range(5):
            data.write_text(str(n))
            self.action("auto-save")
        self.action("auto-save")
        self.assertEqual(len(m.archives(vault)), 4)
        self.assertTrue((vault/manual).exists())
        self.action("auto-toggle")
        data.write_bytes(b"last")
        self.action("auto-save")
        self.assertEqual(len(m.archives(vault)), 4)
        def transfer(stamp,card):
            m.save_action("copy-backup", self.title, self.key, 0, stamp, card)
        m.SD2_INDEX = m.ROOT/"card-path"
        with self.assertRaises(OSError):
            transfer(manual,"1")
        second=m.ROOT/"second"
        second.mkdir()
        m.SD2_INDEX.write_text(str(second))
        with patch.object(m.shutil,"disk_usage") as usage:
            usage.return_value.free = 0
            with self.assertRaisesRegex(ValueError,"space"):transfer(manual,"1")
        self.assertFalse(m.archives(vault,True))
        with patch.object(m, "card_root", side_effect=[second, second, FileNotFoundError()]):
            with self.assertRaises(FileNotFoundError):transfer(manual,"1")
        self.assertFalse(m.archives(vault,True))
        self.assertTrue((vault/manual).exists())
        transfer(manual,"1")
        remote=m.archives(vault,True)[0]
        transfer(remote.name,"2")
        self.assertEqual(data.read_bytes(),b"last")
        self.assertEqual(len(m.archives(vault)),5)
        imported=remote/"files/00000001/chapter"
        imported.write_bytes(b"damaged")
        with self.assertRaisesRegex(ValueError,"hash"):transfer(remote.name,"2")
        self.assertEqual(data.read_bytes(),b"last")
        self.assertEqual(len(m.archives(vault)),5)
        imported.write_bytes(b"first")
        (remote/"owner").write_text("other")
        with self.assertRaises(ValueError):transfer(remote.name,"2")
        m.save_action("restore-selected",self.title,self.key,0,manual,"1")
        self.assertEqual(data.read_bytes(),b"first")
        self.assertTrue(any(p.read_bytes()==b"last" for p in vault.rglob("chapter")))
        with self.assertRaises(ValueError):
            m.save_action("restore-selected",self.title,self.key,0,"../escape","1")

    def test_card_probe_privacy(self):
        self.assertEqual(m.session_summary("[input] sd2 readable")["input_header"],"sd2 readable")
        self.assertIsNone(m.session_summary("[input] sd2 readable private.cci")["input_header"])
        self.assertEqual(m.session_summary("[input] sd1 readable\n[input-size] 3600000000")["input_bytes"],3600000000)
        self.assertIsNone(m.session_summary("[input] sd2 readable\n[input-size] 1 name")["input_bytes"])

    def test_dsp(self):
        asset = Path("runtime/opendsp.cdc")
        asset.parent.mkdir()
        asset.write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "hash"):
            m.install_dsp()
        self.assertFalse((m.ROOT/"save").exists())
        data = (Path(m.__file__).parent/"vendor/opendsp.cdc").read_bytes()
        asset.write_bytes(data)
        for base in [m.ROOT/"save", m.LEGACY]:
            base.mkdir()
            folder = base/"Azahar/sdmc/3ds"
            m.main(["opendsp","","","0","",""])
            self.assertTrue(self.text.getvalue().endswith("dsp new\n"))
            for filename in ["dspfirm.cdc", "opendsp.cdc"]:
                self.assertEqual((folder/filename).read_bytes(), data)
            m.install_dsp()
            self.assertTrue(self.text.getvalue().endswith("dsp ready\n"))
            custom = folder/"dspfirm.cdc"
            custom.write_bytes(b"custom")
            other = folder/"opendsp.cdc"
            other.unlink()
            m.install_dsp()
            self.assertEqual(custom.read_bytes(), b"custom")
            self.assertEqual(other.read_bytes(), data)
            self.assertTrue(self.text.getvalue().endswith("dsp kept\n"))
            other.unlink()
            other.symlink_to(m.ROOT/"outside")
            with self.assertRaises(ValueError):
                m.install_dsp()
            self.assertFalse((m.ROOT/"outside").exists())

    def test_add_cheat(self):
        path=m.cheat_file(self.title)
        self.assertFalse(path.exists())
        code="0123456789ABCDEF"*2
        m.main(["cheat-add",self.title,"","0","Example:"+code,"-"])
        first=b"[Example]\n01234567 89ABCDEF\n01234567 89ABCDEF\n"
        self.assertEqual(path.read_bytes(),first)
        self.assertEqual(m.cheat_sections(first)[1][0][2],[])
        path.write_bytes(first.replace(b"\n", b"\r\n").rstrip()+b"\r\n*preserve")
        initial=path.read_bytes()
        sha=m.hashlib.sha256(initial).hexdigest()
        for label,raw,expected in [("example",code,sha),("  ",code,sha),("New",code,"-"),
            ("New",code[:-1],sha),("New","G"*16,sha),("Bad]\n[Name",code,sha),
            ("New",code*65,sha),("New",code,"0"*64)]:
            with self.assertRaises(ValueError):
                m.add_cheat(self.title,1,label+":"+raw,expected)
            self.assertEqual(path.read_bytes(),initial)
        m.add_cheat(self.title,1,"Other:"+code,sha)
        self.assertEqual(path.read_bytes(),initial+b"\r\n[Other]\r\n01234567 89ABCDEF\r\n01234567 89ABCDEF\r\n")
        self.assertEqual(len(m.cheat_sections(path.read_bytes())[1]),2)

    def test_cheat_switches(self):
        path=m.cheat_file(self.title)
        path.parent.mkdir(parents=True)
        original=b"*notes\r\n[Same]\r\n*use with care\r\n00000000 00000000\r\n"*2
        path.write_bytes(original)
        digest=lambda: m.hashlib.sha256(path.read_bytes()).hexdigest()
        old=digest()
        m.cheat_action("cheat-toggle", self.title, 1, old)
        self.assertEqual(path.read_bytes(), original[:len(original)//2]+original[len(original)//2:].replace(
            b"[Same]\r\n",b"[Same]\r\n*citra_enabled\r\n"))
        with self.assertRaisesRegex(ValueError,"changed"):
            m.cheat_action("cheat-toggle", self.title, 0, old)
        m.cheat_action("cheats-off",self.title,1,digest())
        self.assertEqual(path.read_bytes(),original)
        m.LEGACY.mkdir()
        self.assertTrue(m.cheat_file(self.title).is_relative_to(m.LEGACY))

    def test_core_record(self):
        p=Path("record")
        p.write_bytes(struct.pack("<6IiI",504,1,0x584c4550,42,3,6,14,1)+b"private name")
        m.exit_summary(p,41)
        self.assertEqual(self.text.getvalue(),"")
        m.exit_summary(p,42)
        s=self.text.getvalue()
        self.assertNotIn("private",s)
        self.assertEqual(m.session_summary(s)["termination"],"core_assert")
        self.assertEqual(m.session_summary(s+"[launcher] exit=1 memory_guard=1")["termination"],"memory_guard")

    def test_load_diagnosis(self):
        p=Path("record")
        for code,name in [(0,None),(3,"unknown_format"),(4,"partition"),(5,"crypto_flag"),
                          (0x105,"crypto_flag"),(6,"header_ok"),(7,"compressed"),(0x50008,"read"),(9,None)]:
            p.write_bytes(struct.pack("<6IiI28xI",504,1,0x584c4550,42,1,2,1,0,code)+b"/private/data")
            output=io.StringIO()
            with contextlib.redirect_stdout(output):
                m.exit_summary(p,42)
            log=output.getvalue()
            self.assertNotIn("private",log)
            result=m.session_summary("[peel] FATAL: load\n"+log)
            detail=result["core_exit"]
            self.assertEqual(detail.get("load_stage"),name)
            if name: self.assertEqual(detail["load_diag"],code)
            self.assertEqual(result["termination"],"load_failed" if name else "frontend_fatal")
            if name=="crypto_flag": self.assertEqual(detail["plain_content_hint"],bool(code&256))
            if name=="read": self.assertEqual(detail["errno"],5)

    def test_issue_load_code(self):
        from urllib.parse import unquote_plus
        log = ("[peel] FATAL: /private/secret.3ds\n"
               "[core-exit] phase=2 category=2 status=5 events=1\n")
        for extra in ("", "[load-check] stage=5 plain=1 errno=0\n"):
            info = m.capture_metrics(log + extra + "[input-size] 123456789\n")
            link = m.issue_link("0.2.4-dev", {"runtime":info})
            self.assertIn("Core category=2 status=5", unquote_plus(link))
            self.assertEqual("Load check 0x105" in unquote_plus(link), bool(extra))
            self.assertNotIn("private", link)
            self.assertNotIn("secret", link)
            self.assertNotIn("123456789", link)
            self.assertLessEqual(int(m.qr_bits(link).split()[0]), 110)

    def test_issue_summary(self):
        from urllib.parse import parse_qs, urlsplit
        stats = dict(audio_recoveries=4, audio_dropped_ms=0, audio_stretched_ms=290)
        run = dict(termination="clean", diagnosis=dict(finding="audio", holds_100ms=0),
                   playback_totals=dict(stats, hitches=7, raw="/private/secret.3ds"))
        report = {"runtime":run, "previous":{"diagnosis":{"finding":"both","holds_100ms":88}}}
        link = m.issue_link("0.2.7", report)
        query = parse_qs(urlsplit(link).query)
        self.assertEqual(query["title"], ["[Peel 0.2.7] "])
        body = query["body"][0]
        self.assertTrue(body.startswith("Game:\nWhat happened:\nSteps:\n"))
        self.assertEqual(json.loads(body.split("```json\n")[1].split("\n```")[0]),
                         dict(stats, finding="audio", holds_100ms=0))
        self.assertNotIn("secret", link)
        self.assertLessEqual(int(m.qr_bits(link).split()[0]), 110)
        self.assertEqual(m.issue_summary({}), {"finding":"unknown"})
        self.assertEqual(m.issue_summary({"termination":"memory_guard"}), {"finding":"memory"})
        self.assertEqual(m.issue_summary(dict(run, termination="missing_end"))["finding"], "incomplete")
        self.assertEqual(m.issue_summary(dict(termination="clean", playback_totals={"hitches":9})),
                         {"finding":"limited"})
        run["diagnosis"] = dict(finding="/private/file", holds_100ms=-1)
        run["playback_totals"] = dict(audio_recoveries=True, audio_dropped_ms=10**10, audio_stretched_ms="path")
        self.assertEqual(m.issue_summary(run), {"finding":"unknown"})

    def test_playback_diagnostics(self):
        seg=("[peel    2.625] seg {end:6d}  emu  41.2 fps  shown  59 drop   1 dupe   0 "
             "missvbl  15 flips  58  run avg 14.47 max  240.8 ms  over  11/60  maincpu 58.0%  "
             "commit 0.161 ms  rss 161 MB  under 3 adrop 7 resync 4  lat 39.8  botphase -0.1  "
             "over33 6 hitch 3 maxgap 6  stretch 56 ms\n")
        total=("[peel   91.592] 종료 요청. 프레임 780, 보여 준 것 767, 버린 것 13, "
               "코어가 안 낸 것 0, 놓친 주사 40, 50ms 넘게 멈춘 화면 5, 33ms 넘긴 프레임 9, "
               "소리 끊김 4, 늘여 붙인 소리 264 ms, 버린 소리 7 ms\n")
        rows="".join(seg.format(end=i*60) for i in range(1,13))
        partial=m.capture_metrics(rows)
        self.assertNotIn("playback_totals",partial)
        self.assertEqual(partial["termination"],"missing_end")
        diagnosis="[peel   92.200] Diagnosis v1 result=audio holds_100ms=0\n"
        Path("last.log").write_text(rows+total+diagnosis+"clean exit\n[launcher] exit=0 memory_guard=0\n")
        m.diagnostics()
        run=json.loads(next(Path("diagnostics").glob("*.json")).read_text())["logs"]["runtime"]
        self.assertEqual(run["termination"],"clean")
        self.assertEqual(run["diagnosis"],dict(finding="audio",holds_100ms=0))
        link=next(Path("diagnostics").glob("*.txt")).read_text().strip()
        self.assertEqual(self.text.getvalue().split()[2:4],m.qr_bits(link).split())
        from urllib.parse import parse_qs, urlsplit
        body=parse_qs(urlsplit(link).query)["body"][0]
        self.assertEqual(json.loads(body.split("```json\n")[1].split("\n```")[0]),
                         dict(finding="audio",holds_100ms=0,audio_recoveries=4,
                              audio_stretched_ms=264,audio_dropped_ms=7))
        self.assertEqual(self.text.getvalue().split()[-1],"audio")  # five short hitches, no 100 ms holds
        self.assertEqual([x["end_frame"] for x in run["playback_segments"]],list(range(180,721,60)))
        self.assertEqual(run["playback_segments"][-1],dict(end_frame=720,frames=60,fps=41.2,
            shown=59,dropped=1,dupes=0,max_run_ms=240.8,slow_frames=6,hitches=3,
            audio_recoveries_total=3,audio_dropped_ms_total=7,audio_stretched_ms=56))
        self.assertEqual(run["playback_totals"],dict(frames=780,shown=767,dropped=13,dupes=0,
            hitches=5,slow_frames=9,audio_recoveries=4,audio_stretched_ms=264,audio_dropped_ms=7))
        for line in (seg.format(end=60),total):
            self.assertEqual(m.runtime_samples(line.rstrip()+" /private/file.3ds"),{})
            self.assertEqual(m.runtime_samples(line.replace(" ms","000000000000 ms")),{})
            self.assertEqual(m.runtime_samples(line[:50]),{})

    def test_last_run_finding(self):
        self.assertEqual(m.last_run_finding({}),"unknown")
        run=dict(termination="clean",playback_totals=dict(hitches=6,audio_recoveries=2))
        self.assertEqual(m.last_run_finding(run),"limited")  # no 100 ms count in old logs
        for key,count in (("audio",0),("gaps",1),("both",2),("clean",0),("partial",2),("slow",0),("limited",0)):
            log=f"[peel  73.001] Diagnosis v1 result={key} holds_100ms={count}"
            run.update(m.runtime_samples(log))
            self.assertEqual(m.last_run_finding(run),key)
            self.assertEqual(run["diagnosis"]["holds_100ms"],count)
        for bad in ("-1","1 /private/title.3ds","10000000000"):
            self.assertEqual(m.runtime_samples("Diagnosis v1 result=audio holds_100ms="+bad),{})
        self.assertEqual(m.runtime_samples("Diagnosis v1 result=invalid holds_100ms=0"),{})
        for status,code in (("memory_guard","memory"),("missing_end","incomplete"),
                ("load_failed","load"),("restore_failed","state"),("segfault","error")):
            self.assertEqual(m.last_run_finding(dict(run,termination=status)),code)
        log="[peel] FATAL: /private/secret.3ds\n[core-exit] phase=2 category=2 status=5 events=1\n"
        self.assertEqual(m.last_run_finding(m.capture_metrics(log)),"crypto")
        with patch.object(m,"qr_bits",side_effect=ValueError):
            m.diagnostics()
        self.assertIn("0 - unknown",self.text.getvalue())
        Path("last.log").write_text(log)
        Path("last.1.log").write_text("[launcher] exit=1 memory_guard=1\n")
        m.diagnostics()
        self.assertEqual(self.text.getvalue().split()[-1],"crypto")
        self.assertNotIn("private",self.text.getvalue())

    def test_speed_samples(self):
        r=m.capture_metrics("FF sample cap=2 frames=123 dupes=10 audio=5000 /private/game.3ds")
        self.assertEqual(r["fast_forward"],[dict(cap="2",frames=123,dupes=10,audio=5000)])

    def test_bad_cheats(self):
        for name in ("../invalid","0"*16,"123"):
            with self.assertRaises(ValueError):
                m.cheat_file(name)
        for data in (b"[x]\ninvalid\n", b"\0", b"[x]\n*citra_enabled\n[y]\n00000000 00000000\n",
                     b"[broken\n", b"*citra_enabled\n[x]\n00000000 00000000\n"):
            with self.assertRaises(ValueError):
                m.cheat_sections(data)
        path=m.cheat_file(self.title)
        path.parent.mkdir(parents=True)
        path.symlink_to(Path.cwd()/"VERSION")
        with self.assertRaises(ValueError):
            m.cheat_action("cheats",self.title,0,"")

    def test_regular(self):
        live, vault, _ = m.save_target(self.title,self.key,0)
        data = live/"00000001"
        data.mkdir(parents=True)
        (data/"chapter").write_text("first")
        (live/"00000001.metadata").write_text("meta")
        self.action("backup")
        (data/"chapter").write_text("second")
        self.action("restore")
        self.assertEqual((data/"chapter").read_text(),"first")
        self.assertTrue(any(p.read_text()=="second" for p in vault.rglob("chapter")))
        self.action("remove")
        self.assertFalse(live.exists())
        self.action("restore")
        self.assertEqual((live/"00000001.metadata").read_text(),"meta")

    def test_slots(self):
        for slot in range(1,6):
            live, vault, _ = m.save_target(self.title,self.key,slot)
            live.parent.mkdir(parents=True,exist_ok=True)
            live.write_bytes(bytes([slot]))
            thumb = Path(str(live)+".thumb")
            thumb.write_bytes(b"preview")
            self.action("remove",slot)
            self.assertFalse(live.exists() or thumb.exists())
            self.action("restore",slot)
            self.assertEqual(live.read_bytes(),bytes([slot]))
            self.assertEqual(thumb.read_bytes(),b"preview")
            pointer=(vault/"latest").read_text()
            (vault/pointer/"files"/live.name).write_bytes(b"broken")
            with self.assertRaises(ValueError):
                self.action("restore",slot)
            self.assertEqual(live.read_bytes(),bytes([slot]))

    def test_unsafe(self):
        with self.assertRaises(ValueError):
            m.save_target("00040000../../xx",self.key,0)
        with self.assertRaises(ValueError):
            m.save_target(self.title,"../escape",1)
        with self.assertRaises(ValueError):
            self.action("remove",6)
        with self.assertRaises(ValueError):
            self.action("remove",0)

    def test_session_endings(self):
        prefix = ("[peel    2.500] FF start cap=2 frame=130 elapsed=0.00 frames=0 peak_ms=0.0\n"
                  "[peel    7.500] FF sample cap=2 frames=558 dupes=0 audio=160000 elapsed=5.00 peak_ms=55.1\n")
        result = m.capture_metrics(prefix)
        self.assertEqual(result["termination"], "missing_end")
        self.assertEqual(result["ff_sessions"][-1]["end"], "missing_stop")
        self.assertEqual(result["ff_sessions"][-1]["frames"], 558)
        end = ("[peel   10.500] FF stop cap=2 frame=1020 elapsed=8.00 frames=890 peak_ms=76.4\n"
               "[peel   11.500] Load source=manual result=8\n"
               "[peel   13.500] clean exit\n[launcher] exit=0 memory_guard=0\n")
        result = m.capture_metrics(prefix+end)
        self.assertEqual(result["ff_sessions"][-1]["end"], "stopped")
        self.assertEqual(result["loads"][-1], {"source":"manual", "result":8})
        self.assertEqual(result["termination"], "clean")
        self.assertEqual(result["ff_sessions"][-1]["peak_ms"], 76.4)
        self.assertEqual(m.capture_metrics(end)["ff_sessions"][-1]["start_seen"], False)
        result=m.capture_metrics(prefix+end+prefix+"FF exit cap=2 elapsed=7.12 frames=600 peak_ms=55.1\n"
                                 "clean exit\n[launcher] exit=0 memory_guard=1\n")
        self.assertEqual(result["termination"], "memory_guard")
        self.assertEqual(result["ff_sessions"][-1]["end"], "active_at_exit")
        self.assertEqual(len(result["ff_sessions"]),2)
        self.assertEqual(m.capture_metrics("[launcher] exit=139 memory_guard=0")["termination"],"segfault")
        self.assertEqual(m.capture_metrics("State restore interrupted, stopping core\n[launcher] exit=74 memory_guard=0")["termination"],"restore_failed")
        self.assertEqual(m.capture_metrics("[peel] FATAL: /secret")["termination"],"frontend_fatal")
        from urllib.parse import unquote_plus
        link=unquote_plus(m.issue_link("0.1.5-dev",{"runtime":result}))
        self.assertIn("memory_guard",link)
        self.assertIn("55.1 ms",link)
        self.assertNotIn("/secret",link)

    def test_runtime_summary(self):
        text=("[peel    3.000] Health fast=0 fps=59.8 speed=99.5 cpu=61 gpu=-1 rss=280 free=310\n"
              "FF start cap=2 frame=180\n"
              "Health fast=1 fps=45.0 speed=75.0 cpu=64 gpu=59 rss=283 free=279\n"
              "Stick inputs left=2 calibrated=1\n"
              "Stick inputs left=1 calibrated=0 /private\n"
              "Axes 0 0 16 -29000 0 -32767 0 -32767 0\n"
              "Axes 1 2 19 0 -99999 0 0 0 0\n"
              "[launcher] exit=139 memory_guard=0\n")
        result=m.capture_metrics(text)
        self.assertIsNone(result["health"][0]["gpu_c"])
        self.assertEqual(result["ff_comparison"],[{"before_pct":99.5,"during_pct":75.0}])
        self.assertEqual(result["stick_axes"]["left.left"]["mapped"],[-32767,0])
        self.assertEqual(result["stick_inputs"],{"left_sources":2,"builtin_calibrated":True})
        used=m.runtime_samples(text+"[peel   4.200] Stick priority builtin_left\n")
        self.assertTrue(used["stick_inputs"]["builtin_priority_used"])
        self.assertNotIn("builtin_priority_used",m.runtime_samples(text+"Stick priority builtin_left /private\n")["stick_inputs"])
        self.assertNotIn("stick_inputs",m.runtime_samples("Stick inputs left=1 calibrated=0"))
        self.assertEqual(len(result["stick_axes"]),1)
        self.assertEqual(len(m.capture_metrics(text*20)["health"]),10)
        self.assertEqual(m.capture_metrics("[peel] FATAL: load\n[core-exit] phase=2 category=2 status=5 events=0")["core_exit"]["reason"],"encryption_reported")
        self.assertNotIn("native_fault",result)

    def test_menu_memory_report(self):
        record=("[menu-trim] status=unsupported_os\n[menu-trim] status=requested /private\n"
                "[memory-guard] available_kib=55200 swap_free_kib=0\n")
        self.assertEqual(m.runtime_samples(record),{"menu_trim":"unsupported_os"})
        report=m.capture_metrics(record+"[launcher] exit=143 memory_guard=1\n")
        self.assertEqual(report["memory_at_guard"],{"available_kib":55200,"swap_free_kib":0})
        self.assertNotIn("private",json.dumps(report))
        self.assertNotIn("memory_at_guard",m.capture_metrics("[launcher] exit=0 memory_guard=1\n"))

    def test_stick_octants(self):
        text=("Stick policy zone=15 right=pointer\n"
              "Stick policy zone=10 right=both /private\n"
              "Stick policy zone=99 right=both\n"
              "Axes 0 5 16 21000 -22000 21100 -22100 21100 -22100\n"
              "Axes 1 6 19 -4500 4500 -4500 4500 0 0\n"
              "Axes 1 8 19 0 0 0 0 0 0\n")
        r=m.runtime_samples(text*30)
        self.assertEqual(r["stick_policy"],{"deadzone_pct":15,"right_mode":"pointer"})
        self.assertEqual(len(r["stick_axes"]),2)
        self.assertEqual(r["stick_axes"]["left.up_right"]["mapped"],[21100,-22100])
        self.assertEqual(r["stick_axes"]["right.down_left"]["target"],"pointer")
        self.assertEqual(r["stick_axes"]["right.down_left"]["mapped"],[0,0])
        self.assertNotIn("private",json.dumps(r))
        self.assertEqual(m.runtime_samples("Stick policy zone=0 right=unavailable")["stick_policy"]["deadzone_pct"],0)

    def test_wireless_room_details_are_private(self):
        import urllib.parse
        hidden = ("192.0.2.45", ":24872", "RoomPrivate", "NickPrivate", "PasswordPrivate")
        Path("last.log").write_text(
            "[peel_net] joined RoomPrivate as NickPrivate at 192.0.2.45:24872\n"
            'Room {"nick":"NickPrivate","password":"PasswordPrivate"}\n'
            "clean exit\n[launcher] exit=0 memory_guard=0\n")
        m.diagnostics()
        for suffix in (".json", ".txt"):
            export = next(Path("diagnostics").glob("*" + suffix)).read_text()
            for value in hidden:
                self.assertNotIn(value, urllib.parse.unquote_plus(export))

    def test_relative_fault_only(self):
        ranges=Path("temp")
        ranges.write_text("42\ncore 7f001000 7f00b000 7f000000\n")
        log=Path("standalone.log")
        log.write_text("[peel-run] pid=42\nUnhandled SIGSEGV at pc 0x7f002acc\n")
        m.native_fault(ranges,43)
        self.assertFalse(self.text.getvalue())
        m.native_fault(ranges,42)
        record=self.text.getvalue()
        self.assertEqual(record,"[fault] module=core offset=0x2acc\n")
        self.assertNotIn("native_fault",m.capture_metrics(record))
        Path("last.log").write_text("[launcher] exit=139 memory_guard=0\n"+record)
        m.diagnostics()
        doc=next(Path("diagnostics").glob("*.json")).read_text()
        self.assertNotIn("7f002acc",doc)
        self.assertEqual(json.loads(doc)["logs"]["runtime"]["native_fault"],{"module":"core","offset":"0x2acc"})
        for bad in ("[peel-run] pid=44\nUnhandled SIGSEGV at pc 0x7f002acc\n",
                    "[peel-run] pid=42\nUnhandled SIGSEGV at pc 0x7f00b000\n"):
            log.write_text(bad)
            with contextlib.redirect_stdout(io.StringIO()) as captured:
                m.native_fault(ranges,42)
                self.assertEqual(captured.getvalue(),"")

    def test_panels(self):
        record = m.capture_metrics("Panels top=30 bottom=28 inputs=2 poll_us=18220 cpu=60 gpu=-1")
        self.assertEqual(record["panels"]["poll_to_flip_us"],18220)
        self.assertIsNone(record["panels"]["gpu_peak_c"])
        self.assertIsNone(m.capture_metrics("old version")["panels"])

    def test_export(self):
        Path("last.log").write_text("private.3ds\nFF sample cap=2 frames=80 dupes=2 audio=55\n")
        m.main(["retain"])
        Path("last.log").write_text("/data/roms/secret.3ds title=private\nemu 59.3 fps\nclean exit\n[launcher] exit=0 memory_guard=0\n")
        m.main(["retain"])
        m.diagnostics()
        text=next(Path("diagnostics").glob("*.json")).read_text()
        assert json.loads(text)["logs"]["interrupted"]["fast_forward"][0]["frames"] == 80
        assert "private.3ds" not in text
        self.assertIn("59.3 fps",text)
        self.assertNotIn("secret",text)
        self.assertNotIn("private",text)

        link = next(Path("diagnostics").glob("*.txt")).read_text()
        self.assertTrue(link.startswith("https://github.com/ievy3/Peel-3DS/issues/new?"))
        self.assertNotIn("secret",link)
        self.assertNotIn("private",link)
        self.assertNotIn("roms",link)
        self.assertIn("exported",self.text.getvalue())
        self.assertGreater(len(self.text.getvalue()),441)

    def test_share_settings(self):
        from urllib.parse import urlsplit, parse_qs
        lines = "\n".join(["s.peel_resolution=1.5", "s.peel_language=Traditional Chinese", "s.mods=on",
                           "r.play_seconds=600", "r.speed_pct=99.8", "r.fps_avg=29.9"])
        m.main(["share", "0004000000175E00", "ko", "0", lines, "-"])
        out = self.text.getvalue().split()
        self.assertEqual(out[0], "shared")
        self.assertGreaterEqual(int(out[2]), 21)
        self.assertLessEqual(int(out[2]), 161)
        card = next(Path("shared").glob("*.peel.txt")).read_text()
        self.assertIn("title_id=0004000000175E00\n", card)
        self.assertIn("[settings]\npeel_resolution=1.5\npeel_language=Traditional Chinese\nmods=on\n", card)
        self.assertIn("[result]\nplay_seconds=600\nspeed_pct=99.8\nfps_avg=29.9\n", card)
        self.assertIn("peel=0.1.5-dev\n", card)
        link = next(Path("shared").glob("*.link.txt")).read_text().strip()
        self.assertTrue(link.startswith("https://github.com/ievy3/Peel-3DS-Settings/issues/new?"))
        query = parse_qs(urlsplit(link).query)
        self.assertEqual(query["template"], ["share-settings-ko.yml"])
        self.assertEqual(query["title_id"], ["0004000000175E00"])
        self.assertEqual(query["card"], [card])
        self.assertEqual(out[2:], m.qr_bits(link).split())

    def test_share_template(self):
        self.assertEqual(m.share_template("ko"), "share-settings-ko.yml")
        self.assertEqual(m.share_template("zh-cn"), "share-settings-zh-cn.yml")
        self.assertEqual(m.share_template("zh-hant"), "share-settings-zh-cn.yml")
        self.assertEqual(m.share_template("en"), "share-settings.yml")
        self.assertEqual(m.share_template("-"), "share-settings.yml")

    def test_share_defaults_and_rejects(self):
        card = m.share_card("0.2.8", "0004000000175E00", "")
        self.assertIn("# Peel defaults", card)
        self.assertIn("# No clean run with these settings", card)
        for title, lines in (("0004000000175e00", ""), ("0000000000000000", ""),
                             ("0004000000175E00", "s.peel_resolution=/data/roms/x"),
                             ("0004000000175E00", "s.mods=my profile/../x"),
                             ("0004000000175E00", "s.language=ko"),
                             ("0004000000175E00", "r.name=1"),
                             ("0004000000175E00", "r.speed_pct=abc"),
                             ("0004000000175E00", "x.peel_fps=on"),
                             ("0004000000175E00", "s.peel_fps=on\ns.peel_fps=off"),
                             ("0004000000175E00", "\n".join("s.peel_a%d=on" % i for i in range(65)))):
            with self.assertRaises(ValueError):
                m.share_card("0.2.8", title, lines)

    def site_index(self):
        good = {"settings": {"peel_upscaling": "sgsr1", "peel_render_pace": "auto"}, "cards": 3, "measured": 2,
                "speed_pct": 99.7, "longest_pause_ms": 820.0}
        return {"format": 1, "games": [{"id": self.title, "combos": [
            {"settings": {"peel_resolution": "/data/x"}, "measured": 9},
            {"settings": {"PEEL_GL_VERTEX_W": "off"}, "measured": 8},
            {"settings": {"mods": "on"}, "measured": 7},
            good,
            {"settings": {}, "cards": 1, "measured": 0, "speed_pct": None},
            {"settings": {"peel_resolution": "2"}, "cards": 1, "measured": True},
            {"settings": {"peel_frameskip": "off"}, "cards": 1},
        ]}, {"id": "0004000000999900", "combos": [good]}]}

    def test_recommendations(self):
        combos = m.recommendations(self.site_index(), self.title)
        self.assertEqual(combos[0], (2, 3, 997, 820, [("peel_render_pace", "auto"), ("peel_upscaling", "sgsr1")]))
        self.assertEqual(combos[1], (0, 1, -1, -1, []))
        self.assertEqual(combos[2], (0, 1, -1, -1, [("peel_resolution", "2")]))
        self.assertEqual(len(combos), 3)
        self.assertEqual(m.recommendations(self.site_index(), "0004000000777700"), [])
        for bad in ({}, {"format": 2, "games": []}, {"format": 1, "games": {}}):
            with self.assertRaises(ValueError):
                m.recommendations(bad, self.title)

    def test_recommend_output(self):
        index = self.site_index()
        with patch.object(m, "fetch_index", return_value=index):
            m.main(["recommend", self.title, "-", "0", "-", "-"])
        lines = self.text.getvalue().splitlines()
        self.assertEqual(lines[:4], ["recommend 3", "combo 2 3 997 820 2", "peel_render_pace=auto", "peel_upscaling=sgsr1"])
        self.assertEqual(lines[4], "combo 0 1 -1 -1 0")
        with self.assertRaises(ValueError):
            m.recommend("0000000000000000")

    def test_fetch_index_failures(self):
        class Done:
            def __init__(self, code, out): self.returncode, self.stdout = code, out
        with patch.object(m.subprocess, "run", return_value=Done(22, b"")):
            with self.assertRaisesRegex(ValueError, "network"):
                m.fetch_index()
        with patch.object(m.subprocess, "run", return_value=Done(0, b"<html>")):
            with self.assertRaisesRegex(ValueError, "invalid"):
                m.fetch_index()
        with patch.object(m.subprocess, "run", side_effect=OSError):
            with self.assertRaisesRegex(ValueError, "network"):
                m.fetch_index()
        with patch.object(m.subprocess, "run", return_value=Done(0, b'{"format":1,"games":[]}')) as run:
            self.assertEqual(m.fetch_index()["games"], [])
            cmd = run.call_args[0][0]
            self.assertIn("=https", cmd)
            self.assertEqual(cmd[-1], m.SITE_INDEX)

    def test_memory_report(self):
        from urllib.parse import urlsplit, parse_qs
        report=m.capture_metrics("State load result=0 1.59s RSS=124000 -> 141000 KiB  maxrss 498 MB")
        self.assertEqual(report["states"][-1]["after"],141000)
        link=m.issue_link("0.1.5-dev",{"runtime":report})
        body=parse_qs(urlsplit(link).query)["body"][0]
        self.assertIn("State load (0): 124000 to 141000 KiB",body)
        self.assertIn("Peak RSS: 498 MB",body)
        self.assertTrue(len(m.qr_bits(link))>441)

    def cia(self,group="00040000",flag=0):
        header = bytearray(0x2020)
        tmd = bytearray(0x140+0x9c4+48)
        struct.pack_into("<IHHIIIIQ",header,0,len(header),0,0,64,64,len(tmd),0,64)
        header[32]=128
        struct.pack_into(">I",tmd,0,0x10004)
        tmd[0x18c:0x194]=bytes.fromhex(group+"00123400")
        struct.pack_into(">HH",tmd,0x140+0x9c,32,1)
        struct.pack_into(">HHQ",tmd,0x140+0x9c4+4,0,flag,64)
        path=Path("Example Game.CIA")
        path.write_bytes(header+bytes(32+128)+tmd+bytes((-len(tmd))%64+64))
        return path

    def test_cia(self):
        for group,kind in (("00040000","game"),("0004000e","update"),("0004008c","dlc")):
            path=self.cia(group)
            self.assertEqual(m.package(path)[1:],(32,kind,64,False))
            m.describe(path)
            self.assertIn("missing",self.text.getvalue())
        path=self.cia(flag=1)
        m.describe(path)
        self.assertIn(" encrypted_tmd ", self.text.getvalue())
        with self.assertRaisesRegex(ValueError,"^encrypted_tmd$"):
            m.describe(path,True)
        path.write_bytes(path.read_bytes()[:-1])
        with self.assertRaises(ValueError):
            m.describe(path)
        with self.assertRaises(ValueError):
            m.describe(self.cia("00040138"))

    @unittest.skipUnless(os.name=="posix","requires a shell")
    def test_install_protocol(self):
        path=self.cia()
        m.INSTALLER.write_text('#!/bin/sh\nif [ "$1" = inspect ]; then echo \'{"status":0,"title_id":"0004000000123400","kind":"game","version":32,"bytes":64,"needed":64,"free":500}\'; exit 0; fi\ntest "$1" = install && test "$2" = "Example Game.CIA" || exit 1\necho progress 50\n')
        m.INSTALLER.chmod(0o755)
        with self.assertRaises(ValueError):
            m.describe(path,True,"stale")
        m.describe(path,True,self.title+"-32-64")
        self.assertIn("progress 50\ninstalled",self.text.getvalue())
        helper = m.INSTALLER.read_text()
        for status, reason in ((5, "encrypted_tmd"), (6, "encrypted_ncch")):
            m.INSTALLER.write_text(helper.replace("echo progress 50", f"exit {status}"))
            with self.assertRaisesRegex(ValueError, f"^{reason}$"):
                m.describe(path, True, self.title+"-32-64")


if __name__=="__main__":
    unittest.main()
