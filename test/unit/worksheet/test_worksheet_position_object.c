/*
 * Tests for the lib_xlsx_writer library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include "../ctest.h"
#include "../helper.h"

#include "xlsxwriter/worksheet.h"
#include "xlsxwriter/drawing.h"

/* EMUs per pixel. */
#define EMU_PER_PX 9525

/* Static in worksheet.c; visible in the TESTING build. */
void _worksheet_position_object_emus(lxw_worksheet *self,
                                     lxw_object_properties *image,
                                     lxw_drawing_object *drawing_object);

/* Position a 32x32 pixel object at E9, with column E hidden, and the given
 * horizontal offset into E9. */
static void
_position_over_hidden_col(int32_t x_offset, lxw_drawing_object *drawing)
{
    lxw_worksheet *worksheet = lxw_worksheet_new(NULL);
    lxw_row_col_options options = {.hidden = LXW_TRUE};
    lxw_object_properties props = { 0 };

    worksheet_set_column_opt(worksheet, 4, 4, LXW_DEF_COL_WIDTH, NULL,
                             &options);
    props.row = 8;
    props.col = 4;
    props.x_offset = x_offset;
    props.width = 32;
    props.height = 32;
    _worksheet_position_object_emus(worksheet, &props, drawing);

    lxw_worksheet_free(worksheet);
}

/* A hidden column has no width: the object starts in it and spans the
 * next column. */
CTEST(worksheet, position_object_hidden_col) {

    lxw_drawing_object drawing = { 0 };

    _position_over_hidden_col(0, &drawing);

    ASSERT_EQUAL(4, (int) drawing.from.col);
    ASSERT_EQUAL(0, (int) drawing.from.col_offset);
    ASSERT_EQUAL(5, (int) drawing.to.col);
    ASSERT_EQUAL(32 * EMU_PER_PX, (int) drawing.to.col_offset);
    ASSERT_EQUAL(8, (int) drawing.from.row);
    ASSERT_EQUAL(9, (int) drawing.to.row);
    ASSERT_EQUAL(12 * EMU_PER_PX, (int) drawing.to.row_offset);
}

/* An offset into a hidden column does not move the object's far edge. */
CTEST(worksheet, position_object_hidden_col_offset) {

    lxw_drawing_object drawing = { 0 };

    _position_over_hidden_col(10, &drawing);

    ASSERT_EQUAL(4, (int) drawing.from.col);
    ASSERT_EQUAL(10 * EMU_PER_PX, (int) drawing.from.col_offset);
    ASSERT_EQUAL(5, (int) drawing.to.col);
    ASSERT_EQUAL(32 * EMU_PER_PX, (int) drawing.to.col_offset);
}
