proc log_cmd {cmd} {
  puts ">>> $cmd\n"
  eval "$cmd"
}

log_cmd {sta::set_crpr_enabled false}
log_cmd {read_liberty libs/NangateOpenCellLibrary_typical.lib}
log_cmd {read_verilog max_delay1.v}
log_cmd {link top}
log_cmd {read_sdc max_delay1.sdc}

puts "### Test that set_max_delay are applied properly despite not having the startpoint or endpoint explicitly be part of the cutout\n"

log_cmd {report_checks -digits 4 -fields {net slew input cap fanout}}

log_cmd {cut::create_cutout [get_pins {xor1/A}] [get_nets {x*n x*nn x*nnn _002_ _003_ _004_ _005_}]}

log_cmd {cut::enter_cutout}

log_cmd {report_checks -digits 4 -fields {net slew input cap fanout}}

puts "### See that x2_reg exists in the cutout despite not being in the path above or requested to be in the cutout. It needs to be created to be referred to from the tags.\n"

log_cmd {puts [get_pins x2_reg/Q]}
