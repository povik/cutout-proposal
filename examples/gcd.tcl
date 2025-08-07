proc log_cmd {cmd} {
  puts ">>> $cmd\n"
  eval "$cmd"
}

log_cmd {sta::set_crpr_enabled false}
log_cmd {read_liberty libs/NangateOpenCellLibrary_typical.lib}
log_cmd {read_verilog gcd.v}
log_cmd {link gcd}
log_cmd {read_sdc gcd.sdc}

puts "### Look at the critical path\n"

log_cmd {report_checks -digits 4 -fields {net slew input cap fanout}}

puts "### Create a cutout with a piece of the critical path\n"

log_cmd {cut::create_cutout [get_pins {_764_/* _762_/A1 _762_/A2 _761_/A2}] [get_nets {_310_ _316_ _317_ net43}]}
log_cmd {cut::enter_cutout}

log_cmd {report_checks -path_delay max -digits 4 -fields {net slew input cap fanout}}

puts "### Try sizing within the cutout\n"

log_cmd {replace_cell _762_ NAND2_X1}

log_cmd {report_checks -path_delay max -digits 4 -fields {net slew input cap fanout}}

log_cmd {cut::leave_cutout}

puts "### Execute the same edit in the parent network\n"

log_cmd {replace_cell _762_ NAND2_X1}

log_cmd {report_checks -path_delay max -digits 4 -fields {net slew input cap fanout}}
