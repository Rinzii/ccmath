from io import BytesIO
import os
from pathlib import Path
import runpy
import unittest
from unittest.mock import patch
from urllib.error import HTTPError
from urllib.request import HTTPRedirectHandler


class CompilerReleasesTest(unittest.TestCase):
    def setUp(self):
        self.urlopen = self.enterContext(patch("urllib.request.urlopen"))
        self.feeds = runpy.run_path(Path(__file__).with_name("compiler-releases.py"))["feeds"]

    @patch.dict(os.environ, GH_TOKEN="workflow-token")
    def test_only_github_feeds_receive_the_token(self):
        for compiler, body in (("clang", b'{"tag_name":"llvmorg-23.1.8"}'), ("edg-gnu", b'[{"name":"7.0"}]')):
            self.urlopen.return_value = BytesIO(body)
            self.feeds[compiler]()
            request = self.urlopen.call_args.args[0]
            self.assertEqual(request.get_header("Authorization"), "Bearer workflow-token")

            redirected = HTTPRedirectHandler().redirect_request(request, None, 302, "", {}, "https://gcc.gnu.org/")
            self.assertFalse(redirected.has_header("Authorization"))

        self.urlopen.return_value = BytesIO(b"GCC 16.2")
        self.feeds["gcc"]()
        self.assertFalse(self.urlopen.call_args.args[0].has_header("Authorization"))

    @patch.dict(os.environ, clear=True)
    def test_github_without_token(self):
        self.urlopen.return_value = BytesIO(b'[{"name":"7.0"}]')
        self.assertEqual(self.feeds["edg-gnu"](), "7.0")
        self.assertFalse(self.urlopen.call_args.args[0].has_header("Authorization"))

    def test_rate_limit_still_fails(self):
        self.urlopen.side_effect = HTTPError("https://api.github.com/", 403, "rate limit exceeded", {}, None)
        self.addCleanup(self.urlopen.side_effect.close)
        with self.assertRaises(HTTPError):
            self.feeds["clang"]()
