proc log_cmd {cmd} {
  puts ">>> $cmd\n"
  eval "$cmd"
}

log_cmd {sta::set_crpr_enabled false}
log_cmd {read_liberty libs/NangateOpenCellLibrary_typical.lib}
log_cmd {read_verilog gcd.v}
log_cmd {link gcd}
log_cmd {read_sdc gcd.sdc}

puts "### Look at the reg2reg critical path\n"

log_cmd {report_checks -digits 4 -fields {net slew input cap fanout} -from [all_registers] -to [all_registers]}

puts "### Create a cutout with the path\n"

log_cmd {cut::create_cutout [get_pins {_509_/* _512_/* _517_/* _518_/* _522_/* _544_/* _550_/* _590_/* _620_/* _847_/* _892_/* _893_/* dpath.b_reg.out[4]$_DFFE_PP_/*}] [get_nets {dpath.a_lt_b$in0[3] net66 _075_ _078_ _083_ _084_ _088_ _110_ _116_ net91 _156_ _185_ _382_ _417_ _030_}]}
log_cmd {cut::enter_cutout}

log_cmd {report_checks -path_delay max -digits 4 -fields {net slew input cap fanout}}
