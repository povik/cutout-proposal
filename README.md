# STA cutout proposal

This is a limited prototype of cutout network creation with OpenSTA. The cutouts are intended for speculative evaluation of candidate edits without invalidating the main timer state, and for other uses. This prototype requires patches to the timer, see `third_party/OpenSTA`.

The prototype demonstrates an approach to cutout creation:

 * The cutout network is constructed with a subset of instances and a subset of the connectivity of the parent network. This should imply that its timing graph is a subgraph of the timing graph for the parent network. To account for paths which are not fully contained in the cutout (paths which start or end outside of the cutout, or cross out of the cutout and then return), a new generic kind of constraint is added to the timer: "cutout ingress" and "cutout egress". These constraints are applied to the boundary pins of the cutout in order for the slacks observed on individual vertices within the cutout to model paths in the full network.

 * A user of the cutout infrastructure provides a list of pins and nets of interest. The connectivity between given pins is modeled by the cutout if the connecting net was requested to be a part of the cutout. The cutout creation process will import additional pins and instances to facilitate the construction of the relevant clocks and exception paths. An example: if a path constrained with `set_max_delay` passes through the cutout, but the startpoint and endpoint are not a requested part of the cutout, the instances will be imported anyway in order to facilitate tag creation on the boundary of the cutout. This is demonstrated by the max_delay1 example.

Known limitations of the prototype, which can be addressed in principle but may require additional changes to OpenSTA:

 * No CRPR support
 * No hierarchy support
 * No support for bidirectional drivers anywhere in the cutout
 * No `report_checks` filtering via `-from`, `-to` or `-through` when inside the cutout
 * No support for exception paths other than `set_max_delay`; `set_max_delay` support demonstrates how other exception paths can be tackled
 * Separate rise/fall annotations of net load are not supported by OpenSTA, this adds a small timing discrepancy on the boundary

## Example transcripts

See the sample transcripts in `examples/` (saved with the `.log` extension).
