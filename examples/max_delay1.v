module top(input clk, input x1i, input x2i, output y1, output y2);
  wire _000_, _001_, _002_, _003_, _004_, _005_, _006_, _007_, _008_;
  wire x1, x2;
  DFF_X1 \x1_reg  (.D(x1i),
    .CK(clk),
    .Q(x1),
    .QN(_000_));
  DFF_X1 \x2_reg  (.D(x2i),
    .CK(clk),
    .Q(x2),
    .QN(_001_));

  BUF_X1 \buf1 (.A(x1),
    .Z(_002_));
  BUF_X1 \buf2 (.A(x2),
    .Z(_003_));

  wire x1n, x1nn, x1nnn, x2n, x2nn, x2nnn;
  // The following three buffers are on a path
  // from x1_reg to y1_reg. The set_max_delay constraint
  // should ignore this path
  BUF_X1 \x1_to_y1_delay1 (.A(_002_),
    .Z(x1n));
  BUF_X8 \x1_to_y1_delay2 (.A(x1n),
    .Z(x1nn));
  BUF_X1 \x1_to_y1_delay3 (.A(x1nn),
    .Z(x1nnn));

  // Ditto x2_reg to y2_reg
  BUF_X1 \x2_to_y2_delay4 (.A(_003_),
    .Z(x2n));
  BUF_X8 \x2_to_y2_delay5 (.A(x2n),
    .Z(x2nn));
  BUF_X1 \x2_to_y2_delay6 (.A(x2nn),
    .Z(x2nnn));

  XOR2_X1 \xor1 (.A(_002_),
  	.B(_003_),
    .Z(_004_));
  XOR2_X1 \xor2 (.A(_004_),
  	.B(x1nnn),
    .Z(_005_));
  XOR2_X1 \xor3 (.A(_004_),
  	.B(x2nnn),
    .Z(_006_));

  BUF_X1 \buf3 (.A(_005_),
    .Z(_007_));
  BUF_X1 \buf4 (.A(_006_),
    .Z(_008_));

  DFF_X1 \y1_reg  (.D(_007_),
    .CK(clk),
    .Q(y1),
    .QN(_009_));
  DFF_X1 \y2_reg  (.D(_008_),
    .CK(clk),
    .Q(y2),
    .QN(_010_));
endmodule
