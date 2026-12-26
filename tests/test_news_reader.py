"""Simulated news feed cases. No real site or device is used."""
from datetime import datetime
import gzip
import io
import json
from pathlib import Path
import sys
import unittest
from urllib.error import HTTPError
from unittest.mock import patch
from email.message import Message

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools/next"))
import news_reader as news


def items(n=10):
    return [{"id":str(i), "rank":i, "storyPublicId":f"{i:08d}-0000-0000-0000-000000000000",
             "links":{"aihot":"https://aihot.news/hot"}, "title":f"示例 {i}"} for i in range(n,0,-1)]


def result(**fields):
    stream = io.BytesIO(gzip.compress(json.dumps(dict(schemaVersion=1, **fields)).encode()))
    stream.status = 200
    stream.headers = Message()
    stream.headers["Content-Type"] = "application/json"
    stream.headers["Content-Encoding"] = "gzip"
    stream.headers["ETag"] = '"demo"'
    return stream


class ReaderTests(unittest.TestCase):
    def setUp(self):
        self.app = news.Reader()

    def test_only_five_can_request_details(self):
        with patch.object(self.app.http, "open", return_value=result(items=items())) as fetch:
            status, content, wait = self.app.read("hot-topics")
            self.assertEqual((status, wait), (200, 0))
            self.assertEqual({it["rank"] for it in content["items"]}, set(range(1,6)))
            self.assertEqual(len(self.app.accepted), 5)
            for invalid in ("../hot-topics", "stories/"+items()[0]["storyPublicId"], "https://example.org"):
                self.assertEqual(self.app.read(invalid)[0],404)
            self.assertEqual(self.app.read("hot-topics")[0],429)
            fetch.assert_called_once()

    def test_no_substitution(self):
        for group in (items(4),items(4)+items(1)):
            app = news.Reader()
            with patch.object(app.http, "open", return_value=result(items=group)):
                with self.assertRaises(ValueError):
                    app.read("hot-topics")

    def test_only_reuse_after_validation(self):
        stale = HTTPError("",304,"Not Modified",{},None)
        with patch.object(self.app.http,"open",side_effect=[result(items=items()), stale]) as fetch:
            first = self.app.read("hot-topics")
            self.app.next.clear()
            self.assertEqual(first, self.app.read("hot-topics"))
            self.assertEqual(fetch.call_args[0][0].get_header("If-none-match"), '"demo"')

    def test_block_and_retry(self):
        for code in (429,567,503):
            app = news.Reader()
            with patch.object(app.http,"open",side_effect=HTTPError("",code,"",{"Retry-After":"130"},None)) as fetch:
                self.assertEqual(app.read("hot-topics")[0],code)
                status,_,wait = app.read("dailies/latest")
                self.assertEqual(status,429)
                self.assertGreaterEqual(wait,129)
                fetch.assert_called_once()

    def test_limit_and_unsupported_encoding(self):
        with self.assertRaises(ValueError):
            news.decode(io.BytesIO(gzip.compress(b"x"*(news.LIMIT+1))), "gzip")
        with self.assertRaises(ValueError):
            news.decode(io.BytesIO(b"{}"), "br")

    def test_daily_is_separate(self):
        today = str(datetime.now(news.BJ).date())
        with patch.object(self.app.http,"open",return_value=result(report={"date":today})):
            self.assertEqual(self.app.read("dailies/latest")[0],200)
            self.assertEqual(self.app.read("dailies/latest")[0],429)
            self.assertNotIn("hot-topics",self.app.next)
