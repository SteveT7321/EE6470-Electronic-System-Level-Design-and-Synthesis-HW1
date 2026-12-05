#include "mmfilter.h"

mmfilter::mmfilter(sc_module_name n) : sc_module(n) {
  SC_THREAD(do_filter);
  sensitive << i_clk.pos();
  dont_initialize();
  reset_signal_is(i_rst, false);
}

void mmfilter::do_filter() {
  // Data buffers, kept between two output pixels of the same row:
  //   win : the 5x5 pixel window (4 of its 5 columns are reused -> 20 pixels)
  //   med : the 3x3 medians      (2 of its 3 columns are reused ->  6 medians)
  unsigned char win[3][WIN][WIN] = {};       // [channel][row][column]
  unsigned char med[3][MASK_Y][MASK_X] = {}; // [channel][row][column]

  while (true) {
    if (i_buffer.read()) {
      // First pixel of a row: the window is new, read all 25 pixels
      for (int v = 0; v < WIN; ++v) {
        for (int u = 0; u < WIN; ++u) {
          win[0][v][u] = i_r.read();
          win[1][v][u] = i_g.read();
          win[2][v][u] = i_b.read();
        }
      }
      // 1. Median filter: all 9 medians have to be computed
      for (int c = 0; c < 3; ++c)
        for (int v = 0; v < MASK_Y; ++v)
          for (int u = 0; u < MASK_X; ++u)
            med[c][v][u] = median3x3(win[c], v, u);
    } else {
      // The window moved one pixel to the right: shift the buffers by one
      // column and read only the 5 pixels of the new right-most column
      for (int c = 0; c < 3; ++c) {
        for (int v = 0; v < WIN; ++v)
          for (int u = 0; u < WIN - 1; ++u)
            win[c][v][u] = win[c][v][u + 1];
        for (int v = 0; v < MASK_Y; ++v)
          for (int u = 0; u < MASK_X - 1; ++u)
            med[c][v][u] = med[c][v][u + 1];
      }
      for (int v = 0; v < WIN; ++v) {
        win[0][v][WIN - 1] = i_r.read();
        win[1][v][WIN - 1] = i_g.read();
        win[2][v][WIN - 1] = i_b.read();
      }
      // 1. Median filter: only the 3 medians of the new column are computed
      for (int c = 0; c < 3; ++c)
        for (int v = 0; v < MASK_Y; ++v)
          med[c][v][MASK_X - 1] = median3x3(win[c], v, MASK_X - 1);
    }

    // 2. Mean filter: weighted average of the 9 medians
    o_result_r.write(mean3x3(med[0]));
    o_result_g.write(mean3x3(med[1]));
    o_result_b.write(mean3x3(med[2]));

    wait(5); // emulate module delay
  }
}
