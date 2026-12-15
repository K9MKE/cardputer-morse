// SPDX-License-Identifier: GPL-3.0-or-later
// Two-part case for the Cardputer key adapter PCB (22 x 28 x 1.6 mm).
// Print both parts flat side down, PLA or PETG, 0.2 mm layers, no supports.
//
//   openscad -D 'part="base"' -o base.stl key-adapter-case.scad
//   openscad -D 'part="lid"'  -o lid.stl  key-adapter-case.scad
//
// The jack hole is split between base and lid at the jack's axis, so the
// board drops in from above with the jack already soldered. If your jack's
// axis sits at a different height, change jack_axis and reprint.

part = "both";          // "base", "lid" or "both"

pcb_w = 22;  pcb_l = 28;  pcb_t = 1.6;
clr = 0.3;              // gap around the board
wall = 1.6;
floor_t = 1.2;
standoff = 2.0;         // room for through-hole leads under the board
jack_axis = 2.6;        // jack centre above the board's top face
jack_d = 6.6;           // hole for the jack's nose
cable_w = 5.5;          // Grove cable exit (top edge of the board)
cable_h = 3.0;          // total height, split between base and lid
above = 6.5;            // inside height above the board (jack is ~5 mm)
lid_t = 1.2;
lip = 1.2;              // lid lip that drops inside the walls
lip_clr = 0.15;
r = 2.0;                // corner radius
$fn = 48;

in_w = pcb_w + 2 * clr;
in_l = pcb_l + 2 * clr;
out_w = in_w + 2 * wall;
out_l = in_l + 2 * wall;
pcb_z = floor_t + standoff;                 // underside of the board
split_z = pcb_z + pcb_t + jack_axis;        // base / lid split
top_z = pcb_z + pcb_t + above;              // outside top of the lid

module rbox(w, l, h, rr) {
    linear_extrude(h) offset(rr) offset(-rr) square([w, l]);
}

// Board-space x (0..22) and y (0..28, jack at y = 28) to case coordinates.
function bx(x) = wall + clr + x;
function by(y) = wall + clr + y;

module jack_hole() {
    translate([bx(pcb_w / 2), out_l - wall - 1, split_z])
        rotate([-90, 0, 0]) cylinder(d = jack_d, h = wall + 2);
}

module cable_cut(z0, z1) {
    translate([bx(pcb_w / 2) - cable_w / 2, -1, z0]) cube([cable_w, wall + 2, z1 - z0]);
}

module base() {
    difference() {
        rbox(out_w, out_l, split_z, r);
        // cavity
        translate([wall, wall, floor_t]) cube([in_w, in_l, split_z]);
        jack_hole();
        // cable exit: a notch that the lid closes
        cable_cut(split_z - cable_h / 2, split_z + 1);
    }
    // corner posts the board sits on, clear of the jack's pegs
    for (p = [[1.2, 1.2], [pcb_w - 1.2, 1.2], [1.2, pcb_l - 1.2], [pcb_w - 1.2, pcb_l - 1.2]])
        translate([bx(p[0]), by(p[1]), 0]) cylinder(d = 2.2, h = pcb_z);
}

module lid() {
    h = top_z - split_z;
    difference() {
        union() {
            rbox(out_w, out_l, lid_t, r);
            // walls from the split up to the top
            difference() {
                rbox(out_w, out_l, h, r);
                translate([wall, wall, -1]) cube([in_w, in_l, h + 2]);
            }
            // lip that drops inside the base walls
            translate([wall + lip_clr, wall + lip_clr, 0])
                difference() {
                    cube([in_w - 2 * lip_clr, in_l - 2 * lip_clr, h + lip]);
                    translate([lip, lip, -1]) cube([in_w - 2 * lip_clr - 2 * lip, in_l - 2 * lip_clr - 2 * lip, h + lip + 2]);
                }
            // pins that hold the board down at its free corners
            for (p = [[1.2, 1.2], [pcb_w - 1.2, 1.2]])
                translate([bx(p[0]), by(p[1]), 0]) cylinder(d = 2.0, h = top_z - (pcb_z + pcb_t));
        }
        // The lid is modelled upside down: z = 0 is its outside face, so
        // mirror the split-line features.
        translate([0, 0, h]) mirror([0, 0, 1]) translate([0, 0, -split_z]) {
            jack_hole();
            cable_cut(split_z - 1, split_z + cable_h / 2);
        }
        // lip clearance at the jack and the cable exit
        translate([bx(pcb_w / 2) - jack_d / 2 - 0.5, out_l - wall - lip - 1, h - 0.01]) cube([jack_d + 1, lip + 2, lip + 1]);
        translate([bx(pcb_w / 2) - cable_w / 2, wall - 1, h - 0.01]) cube([cable_w, lip + 2, lip + 1]);
        // label
        translate([out_w / 2, out_l / 2, -0.01]) linear_extrude(0.4) mirror([1, 0, 0])
            text("DIT DAH", size = 3.2, halign = "center", valign = "center", font = "DejaVu Sans:style=Bold");
    }
}

if (part == "base") base();
else if (part == "lid") lid();
else { base(); translate([out_w + 5, 0, 0]) lid(); }
