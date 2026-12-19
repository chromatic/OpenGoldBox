"""Exercise tools/nightly_review/nightly_review.py's decisions without GitHub, Claude or Podman."""
import importlib.util
import json
from pathlib import Path
import unittest
from unittest import mock

spec = importlib.util.spec_from_file_location(
    "nightly_review", Path(__file__).resolve().parents[1] / "tools/nightly_review/nightly_review.py")
nightly_review = importlib.util.module_from_spec(spec)
spec.loader.exec_module(nightly_review)

SHA = "b" * 40
PULL = nightly_review.PullRequest(7, "A change", "someone", "main", "")


def comments_page(*comments):
    """`gh api --paginate --slurp`'s answer: a list of pages of comments."""
    return json.dumps([[{"user": {"login": login}, "body": body} for login, body in comments]])


class SecurityVerdict(unittest.TestCase):
    def verdict(self, answer):
        with mock.patch.object(nightly_review, "ask_claude", return_value=answer):
            return nightly_review.security_review("diff")[0]

    def test_a_clear_safe_verdict_allows_the_build(self):
        self.assertTrue(self.verdict("No security concerns found.\n\nVERDICT: SAFE"))

    def test_anything_else_fails_closed(self):
        for answer in ("Looks fine.\nVERDICT: SUSPICIOUS", "VERDICT: SAFE\nbut wait",
                       "No verdict at all", "", "VERDICT: SAFE!"):
            with self.subTest(answer=answer):
                self.assertFalse(self.verdict(answer))


class AlreadyReviewed(unittest.TestCase):
    def reviewed(self, *comments):
        with mock.patch.object(nightly_review, "gh", return_value=comments_page(*comments)):
            return nightly_review.already_reviewed(PULL, SHA, "reviewer")

    def test_the_reviewers_marker_for_this_commit_counts(self):
        self.assertTrue(self.reviewed(("reviewer", nightly_review.MARKER.format(sha=SHA))))

    def test_a_marker_from_anyone_else_does_not(self):
        self.assertFalse(self.reviewed(("stranger", nightly_review.MARKER.format(sha=SHA))))

    def test_a_review_of_an_earlier_commit_does_not(self):
        self.assertFalse(self.reviewed(("reviewer", nightly_review.MARKER.format(sha="c" * 40))))


class Comment(unittest.TestCase):
    def test_a_flagged_pull_request_says_it_was_not_built(self):
        body = nightly_review.comment_body(SHA, "Bad.\nVERDICT: SUSPICIOUS", False, None, None)
        self.assertIn("**Not built:**", body)
        self.assertNotIn("### Build and tests", body)
        self.assertTrue(body.rstrip().endswith(nightly_review.MARKER.format(sha=SHA)))

    def test_a_long_review_is_cut_but_keeps_its_marker(self):
        build = nightly_review.BuildResult("passed", "ok", Path("log"))
        body = nightly_review.comment_body(SHA, "fine\nVERDICT: SAFE", True, build, "x" * 100_000)
        self.assertLess(len(body), nightly_review.COMMENT_LIMIT_CHARACTERS + 200)
        self.assertIn(nightly_review.MARKER.format(sha=SHA), body)


class LogSummaries(unittest.TestCase):
    def test_failed_tests_are_listed(self):
        log = ("== test (quick)\n99% tests passed, 1 tests failed out of 400\n"
               "Total Test time (real) = 10 sec\nThe following tests FAILED:\n"
               "\t255 - opengold_localization_check (Failed)\n")
        summary = nightly_review.test_summary(log)
        self.assertIn("1 tests failed", summary)
        self.assertIn("opengold_localization_check", summary)

    def test_build_errors_are_picked_from_the_noise(self):
        log = "[1/9] Building\nFAILED: a.o\na.cpp:3:1: error: oops\n[2/9] Building\n"
        self.assertEqual(nightly_review.build_errors(log), "FAILED: a.o\na.cpp:3:1: error: oops")


class OnePullRequestFailing(unittest.TestCase):
    def test_its_failure_becomes_its_summary_line(self):
        with mock.patch.object(nightly_review, "review", side_effect=RuntimeError("tag")), \
                mock.patch("sys.stderr"):
            line = nightly_review.review_or_report(PULL, "reviewer", False, True)
        self.assertEqual(line, "#7 review failed (RuntimeError)")


class Suite(unittest.TestCase):
    def test_rules_changes_run_the_playthroughs_and_others_do_not(self):
        self.assertTrue(nightly_review.needs_playthroughs(["src/OpenGold.Core/src/x.cpp"]))
        self.assertFalse(nightly_review.needs_playthroughs(["docs/README.md", "tools/x.py"]))


if __name__ == "__main__":
    unittest.main()
