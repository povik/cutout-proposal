create_clock -name core_clock -period 1.0 [get_ports {clk}]
set_max_delay -from x1_reg -to y2_reg/D 0.30
set_max_delay -from x2_reg -to y1_reg/D 0.30
