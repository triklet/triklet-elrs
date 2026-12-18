import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from check_version_mark import findings  # noqa: E402
from triklet_tag import parts  # noqa: E402


def image(version=b"4.1.0-triklet-0.1", mark=b"TKHWT\x00\x01\x00"):
    return b"\xff" * 16 + version + b"\x00" + b"\x00" * 7 + mark + b"\xff" * 16


class Parts(unittest.TestCase):
    def test_two_and_three_part_suffixes(self):
        self.assertEqual(parts("4.1.0-triklet-0.1"), (0, 1, 0))
        self.assertEqual(parts("4.1.0-triklet-1.2.3"), (1, 2, 3))

    def test_no_suffix_is_zero(self):
        self.assertEqual(parts("4.1.0"), (0, 0, 0))
        self.assertEqual(parts("feat-triklet-35"), (0, 0, 0))

    def test_a_part_over_255_is_refused(self):
        with self.assertRaises(ValueError):
            parts("4.1.0-triklet-0.256")


class Findings(unittest.TestCase):
    def test_a_release_image_passes(self):
        self.assertEqual(findings(image()), [])
        self.assertEqual(findings(image(), "4.1.0-triklet-0.1"), [])

    def test_a_three_part_version_passes(self):
        self.assertEqual(findings(image(b"4.1.0-triklet-1.2.3", b"TKHWT\x01\x02\x03")), [])

    def test_two_copies_of_the_version_string_pass_when_they_agree(self):
        self.assertEqual(findings(image() + b"4.1.0-triklet-0.1\x00"), [])
        out = findings(image() + b"4.1.0-triklet-0.2\x00")
        self.assertEqual(out, ["version strings differ: 4.1.0-triklet-0.1, 4.1.0-triklet-0.2"])

    def test_a_mark_that_disagrees_is_found(self):
        self.assertEqual(len(findings(image(mark=b"TKHWT\x00\x00\x00"))), 1)

    def test_an_untagged_image_has_no_version_string(self):
        out = findings(image(b"feat-triklet-35", b"TKHWT\x00\x00\x00"))
        self.assertEqual(out, ["version string: none found"])

    def test_an_image_without_the_mark_is_found(self):
        self.assertEqual(findings(image(mark=b"")), ["CRSF mark: 0 found, want 1"])

    def test_a_version_over_twenty_characters_is_found(self):
        out = findings(image(b"10.10.10-triklet-10.10.10", b"TKHWT\x0a\x0a\x0a"))
        self.assertEqual(len(out), 1)
        self.assertIn("25 characters", out[0])

    def test_a_tag_that_differs_is_found(self):
        self.assertEqual(len(findings(image(), "4.1.0-triklet-0.2")), 1)

    def test_a_mark_byte_that_is_a_newline_is_read(self):
        self.assertEqual(findings(image(b"4.1.0-triklet-0.10", b"TKHWT\x00\x0a\x00")), [])


if __name__ == "__main__":
    unittest.main()
