#include "mmfilter.h"

mmfilter::mmfilter(sc_module_name n) : sc_module(n) {
  SC_THREAD(do_filter);
  sensitive << i_clk.pos();
  dont_initialize();
  reset_signal_is(i_rst, false);
}

void mmfilter::do_filter() {
  unsigned char win[3][WIN][WIN];        // [channel][row][column]
  unsigned char med[3][MASK_Y][MASK_X];  // medians of the 3x3 neighbourhood

  while (true) {
    // Read the whole 5x5 window centred on the current pixel (25 pixels)
    for (int v = 0; v < WIN; ++v) {
      for (int u = 0; u < WIN; ++u) {
        win[0][v][u] = i_r.read();
        win[1][v][u] = i_g.read();
        win[2][v][u] = i_b.read();
      }
    }

    unsigned char result[3];
    for (int c = 0; c < 3; ++c) {
      // 1. Median filter: the medians of the pixel and of its 8 neighbours
      for (int v = 0; v < MASK_Y; ++v)
        for (int u = 0; u < MASK_X; ++u)
          med[c][v][u] = median3x3(win[c], v, u);
      // 2. Mean filter: weighted average of those 9 medians
      result[c] = mean3x3(med[c]);
    }

    // Write out the filtered pixel
    o_result_r.write(result[0]);
    o_result_g.write(result[1]);
    o_result_b.write(result[2]);

    wait(5); // emulate module delay
  }
}
