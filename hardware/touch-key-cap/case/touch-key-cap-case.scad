// Touch key cap case for the CardputerZero: a plate that sits on the device's top
// edge and a cover over the main board, with the two touch pad boards standing
// against the inside of the cover's front and back walls on the right.
//
//   PLATE: floor on the device's top edge, no thicker than the header's spacer. A
//          slot for the 2x7 header, a pocket under the board for the solder joints,
//          grooves that locate the bottom edges of the touch boards, and the two
//          tabs that drop into the device's slots (as M5Stack's own caps do).
//   COVER: a shell down to the device on all four sides. Jack hole in the left end,
//          thin wall over each touch pad, a pin-hole over the status LED, bosses
//          for the two screws, and posts that hold the board down.
//   Hardware: 2 M2 heat-set inserts (M2 x 3, 3.2 mm outside) in the cover's bosses,
//          2 M2 x 8 flat-head screws up through the plate and board into them,
//          2 M2 x 6 pan-head screws from the back through the tabs into the device.
//
// Frame used below (the same numbers as the KiCad board): x along the device, 0 at
// the jack end; y across, 0 at the back face, 23.1 at the screen face; z up from the
// top edge. That frame is mirror-imaged, so real() flips y to make true parts.
// Print both parts top face down, without supports. PETG or PLA.

include <board-params.scad>

part = "both";   // "plate", "cover", "both" or "assembly"

/* [Device (from M5Stack's model, M5_Hardware C154_CardputerZero)] */
dev_l = 84.0;
dev_t = 23.1;
lego_x = [34, 50];
lego_y = 4.0;

/* [Fit] */
top       = 1.2;    // cover roof
end_wall  = 1.6;    // jack end
far_wall  = 1.0;    // far (touch pad) end: leaves 0.4 mm past the main board
inner_h   = 11.8;   // inside height of the cover above the device's top edge
slip      = 0.15;   // plate to cover
fit       = 0.2;    // boards to their pockets
floor_t   = header_gap - 0.1;
web_t     = 1.0;    // floor under the main board, to clear the joints underneath
ledge     = 1.0;
groove_d  = floor_t - pad_z0 + 0.1;   // the touch boards' lower edges sit in these

/* [Jack] */
jack_d      = 6.4;  // hole for the jack's nose
jack_axis_h = 3.0;  // barrel centre above the board's top (measure yours)
plug_recess_d = 9.5;
plug_recess   = 0.6;

/* [Touch pads] */
pad_wall  = 0.8;    // wall left over each pad (thinner = more sensitive)
pad_dish  = true;   // shallow finger recess over each pad, so you can find it by feel

/* [Tabs into the device's top-edge slots] */
use_tabs        = true;
pocket_tab_x    = [14, 70];
pocket_tab_y    = 8.6;    // from the back face
pocket_tab_t    = 3.0;
pocket_tab_w    = 3.7;
pocket_tab_drop = 5.5;
pocket_tab_hole_z = -3.7;
pocket_tab_hole = 2.2;
use_posts  = false;       // LEGO-hole posts, as on the older cap
post_d     = 4.72;
post_flats = 4.1;
post_len   = 6.0;

/* [Screws] */
m2_clear    = 2.3;
m2_csk      = 4.0;
insert_hole = 3.2;
insert_len  = 3.0;
boss_d      = 5.0;
led_hole    = 1.6;

$fn = 48;

z_btop = header_gap + board_t;
cov_h  = inner_h + top;
ix0 = end_wall;          ix1 = dev_l - far_wall;
iy0 = wall;              iy1 = dev_t - wall;

module real() translate([0, dev_t, 0]) mirror([0, 1, 0]) children();

module plate() {
  difference() {
    translate([ix0 + slip, iy0 + slip, 0]) cube([ix1 - ix0 - 2*slip, iy1 - iy0 - 2*slip, floor_t]);
    // pocket for the joints under the main board; its edges rest on a ledge
    difference() {
      translate([board_x0 + ledge, board_y0 + ledge, web_t]) cube([board_x1 - board_x0 - 2*ledge, board_y1 - board_y0 - 2*ledge, floor_t]);
      if (use_posts) for (x = lego_x) translate([x, lego_y, 0]) cylinder(d=6.2, h=floor_t);
      if (use_tabs) for (x = pocket_tab_x) translate([x - pocket_tab_w/2 - 1, pocket_tab_y - 1, 0]) cube([pocket_tab_w + 2, pocket_tab_t + 2, floor_t]);
      for (h = holes) translate([h[0], h[1], 0]) cylinder(d=5.5, h=floor_t);
    }
    // the jack end, where the board stops short of the wall
    translate([ix0 - 1, board_y0 + ledge, web_t]) cube([board_x0 - ix0 + 1 + ledge, board_y1 - board_y0 - 2*ledge, floor_t]);
    // relief for every through-hole joint, even where the floor is kept thick
    for (q = tht_pins) translate([q[0], q[1], web_t]) cylinder(d=2.6, h=floor_t);
    // header slot
    translate([hdr_x - 9.3, hdr_y - 2.95, -1]) cube([18.6, 5.9, floor_t + 2]);
    // grooves for the touch boards, against the walls
    for (y = [iy0 - 1, iy1 - pad_t - fit])
      translate([pad_x0 - fit, y, floor_t - groove_d]) cube([pad_x1 - pad_x0 + 2*fit, pad_t + fit + 1, groove_d + 1]);
    // countersunk screws up through the plate
    for (h = holes) translate([h[0], h[1], 0]) {
      translate([0, 0, -1]) cylinder(d=m2_clear, h=floor_t + 2);
      translate([0, 0, -0.01]) cylinder(d1=m2_csk, d2=m2_clear, h=(m2_csk - m2_clear)/2);
    }
  }
  if (use_posts) for (x = lego_x) translate([x, lego_y, 0]) post();
  if (use_tabs) for (x = pocket_tab_x) pocket_tab(x);
}

module pocket_tab(x) {
  r = 1.6;
  translate([x, pocket_tab_y, 0]) difference() {
    hull() {
      translate([-pocket_tab_w/2, 0, -0.01]) cube([pocket_tab_w, pocket_tab_t, 0.02]);
      for (sx = [-1, 1]) translate([sx*(pocket_tab_w/2 - r), 0, -pocket_tab_drop + r]) rotate([-90, 0, 0]) cylinder(r=r, h=pocket_tab_t);
    }
    translate([0, -1, pocket_tab_hole_z]) rotate([-90, 0, 0]) cylinder(d=pocket_tab_hole, h=pocket_tab_t + 2);
  }
}

module post() {
  intersection() {
    union() {
      translate([0, 0, -post_len + 0.8]) cylinder(d=post_d, h=post_len - 0.8 + 0.01);
      translate([0, 0, -post_len]) cylinder(d1=post_d - 1.2, d2=post_d, h=0.8);
    }
    translate([-5, -post_flats/2, -post_len - 1]) cube([10, post_flats, post_len + 1]);
  }
}

module cover() {
  jz = z_btop + jack_axis_h;
  difference() {
    cube([dev_l, dev_t, cov_h]);
    // inside, open at the bottom
    translate([ix0, iy0, -1]) cube([ix1 - ix0, iy1 - iy0, inner_h + 1]);
    // jack hole, with a shallow recess for the plug's shoulder
    translate([-1, jack_y, jz]) rotate([0, 90, 0]) cylinder(d=jack_d, h=end_wall + 2);
    translate([-0.01, jack_y, jz]) rotate([0, 90, 0]) cylinder(d=plug_recess_d, h=plug_recess);
    // thin the walls over the touch pads (from outside): a flat recess, and
    // with pad_dish a finger dish in it whose deepest point leaves pad_wall
    for (side = [0, 1]) {
      cut  = wall - pad_wall;
      flat = pad_dish ? cut / 2 : cut;
      y = side == 0 ? -1 : dev_t - flat;
      translate([pad_x0 + 0.5, y, pad_z0 + 0.8]) cube([pad_x1 - pad_x0 - 1.0, flat + 1, pad_z1 - pad_z0 - 1.6]);
      if (pad_dish) {
        r = 6.15;
        yc = side == 0 ? -(r - cut) : dev_t + (r - cut);
        translate([(pad_x0 + pad_x1)/2, yc, (pad_z0 + pad_z1)/2]) scale([2.4, 1, 1]) sphere(r=r, $fn=64);
      }
    }
    // status LED
    translate([led[0], led[1], inner_h - 1]) cylinder(d=led_hole, h=top + 2);
    // flat heads of the screws, below the plate
    for (h = holes) translate([h[0], h[1], -1]) cylinder(d=m2_csk + 0.4, h=1);
  }
  // bosses down to the board, each with a heat-set insert pressed in from below
  for (h = holes) translate([h[0], h[1], z_btop + 0.05]) difference() {
    cylinder(d=boss_d, h=inner_h - z_btop);
    translate([0, 0, -1]) cylinder(d=insert_hole, h=insert_len + 0.5 + 1);
    translate([0, 0, -1]) cylinder(d=m2_clear, h=insert_len + 2.5 + 1);
  }
  // posts that hold the main board down on the plate's ledge
  for (p = [[4.0, 3.6], [4.0, 19.5], [31.4, 11.6], [81.7, 3.4], [82.0, 19.7]])
    translate([p[0], p[1], z_btop + 0.05]) cylinder(d=2.2, h=inner_h - z_btop);
}

// Stand-ins for checking the fit
module board_dummy() {
  color("green") translate([board_x0, board_y0, header_gap]) cube([board_x1 - board_x0, board_y1 - board_y0, board_t]);
  color("silver") translate([jack_nose_x, jack_y - 3, z_btop]) cube([jack_back_x - jack_nose_x, 6, 5.5]);
  color("gold") for (y = [wall, dev_t - wall - pad_t]) translate([pad_x0, y, pad_z0]) cube([pad_x1 - pad_x0, pad_t, pad_z1 - pad_z0]);
}

if (part == "plate") real() translate([0, 0, floor_t]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) plate();
else if (part == "cover") real() translate([0, 0, cov_h]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) cover();
else if (part == "both") real() { plate(); translate([0, -32, 0]) cover(); }
else if (part == "assembly") real() { plate(); board_dummy(); %cover(); }
