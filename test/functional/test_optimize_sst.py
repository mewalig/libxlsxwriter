###############################################################################
#
# Tests for libxlsxwriter.
#
# Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
#

import os
from zipfile import ZipFile
import base_test_class

# SST_FILE_CAP and SST_ROWS in src/test_optimize_sst03.c.
SST_FILE_CAP = 1024 * 1024
SST_ROWS = 20000


class TestCompareXLSXFiles(base_test_class.XLSXBaseTest):
    """
    Test the shared string table budget of constant_memory workbooks.

    """

    def test_optimize_sst01(self):
        # Rows written in constant_memory mode have no spans attribute.
        self.ignore_elements = {'xl/worksheets/sheet1.xml': ['<row']}
        self.run_exe_test('test_optimize_sst01', 'simple01.xlsx')

    def test_optimize_sst02(self):
        self.run_exe_test('test_optimize_sst02', 'simple01.xlsx')

    def test_optimize_sst03(self):
        self.got_filename = 'test/functional/src/test_optimize_sst03.xlsx'
        got = os.system("cd test/functional/src; ./test_optimize_sst03")
        self.assertEqual(got, self.no_system_error)

        with ZipFile(self.got_filename, 'r') as got_zip:
            sst = got_zip.read('xl/sharedStrings.xml')

        self.assertGreater(len(sst), SST_FILE_CAP)
        self.assertTrue(sst.endswith(b'</sst>'))
        self.assertEqual(sst.count(b'<si>'), SST_ROWS)
