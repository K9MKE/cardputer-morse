// CardputerZero key-jack cap, built like M5Stack's own caps:
//   PLATE: a thin floor that sits flat on the device's top edge, with a slot the header
//          drops through and two Technic-style posts underneath that plug into the two
//          LEGO holes on the top edge. The floor is no thicker than the header's plastic
//          spacer, so the board and header sit exactly as close to the device as before.
//          Under the board it is thinner, to clear the solder joints.
//   COVER: an almost-closed shell over the board, down to the top edge on every side.
//          The jack end is open just enough for the board's end and the jack to pass, so
//          the jack sits a little proud of the case. Four posts inside hold the board
//          down on the plate.
//   HARDWARE: two M2 screws up through the plate into the cover at the far end make the
//          plate, board and cover one unit, so it comes off in one piece. Two M2 screws
//          through tabs on the cover's back lip go into the device's own brass inserts
//          (the ones M5Stack's caps use) and hold the whole cap down.
// Set part = "plate", "cover" or "both".
//
// Positions come from M5Stack's own model (M5_Hardware/Products/C154_CardputerZero):
//   top edge 84.0 x 23.1 mm; EXT header opening 18.5 x 5.8 mm, centred along the
//   length, 9.75 mm in from the screen face; two LEGO holes in the top edge at x = 34
//   and 50 mm, 4.0 mm in from the back face: 4.85 mm bore with flats 4.22 mm apart
//   (the flats face the front and back), about 7 mm deep, with a 6.2 mm chamfer.
//
// Frame: x along the device (0 = jack end), y across (0 = back face, 23.1 = screen
// face), z up from the top edge.
// Print the plate top face down (posts up) and the cover top face down. No supports.
// PETG is best: the posts and the cover's clips need to flex a little.
// Hardware: 2 x M2 x 8 flat-head (countersunk) screws, plate into cover; 2 x M2 x 5
// pan-head screws, cover tabs into the device. Self-tapping or machine screws both work
// in the 1.7 mm pilot holes.

part = "both";
// Which end the jack sticks out of, looking at the screen with the top edge up.
// "left" matches the protoboard layout drawing (column A on the left, row 1 nearest you).
jack_side = "left";

/* [Measure these] */
board_l     = 76.0;  // board length after trimming 4 mm off the A end
z_margin    = 8.25;  // untouched Z end: edge to the centre of the Z holes
board_w     = 20.0;
board_t     = 1.6;
header_gap  = 2.5;   // board underside above the device's top edge: the header spacer
parts_h     = 7.0;   // tallest part above the board (the jack body) plus room
jack_d      = 6.5;
jack_body_w = 10.2;  // jack body width across the board
jack_body_h = 5.2;   // jack body height above the board
jack_front  = 0.0;   // jack front face behind the board's cut edge (negative if it overhangs)
jack_proud  = 0.5;   // how far the jack front stands out past the cover
jack_axis_h = 2.7;   // barrel centre above the board top
plug_recess_d = 9.5;
plug_recess   = 0.6;

/* [Device (from M5Stack's model)] */
dev_l = 84.0;
dev_t = 23.1;
hdr_x = 42.0;
hdr_y = dev_t - 9.75;
lego_x = [34, 50];
lego_y = 4.0;
lego_depth = 7.0;

/* [Technic-style posts] */
post_d     = 4.6;    // bore is 4.85: a sliding fit, the bead does the holding
post_flats = 3.98;   // flats are 4.22 apart
post_len   = 6.0;    // stops short of the bottom of the 7 mm hole
post_slot  = 1.0;    // split so the halves squeeze together
slot_len   = 3.6;    // shorter split leaves a solid, stronger root
bead_d     = 4.95;   // gentle click bead near the tip (was 5.1, too tight)
bead_z     = 4.4;    // depth of the bead's widest point
root_d     = 6.0;    // fillet at the root, sits in the hole's chamfered mouth

/* [Board placement] */
pitch = 2.54;
A_hole_from_edge    = board_l - 25*pitch - z_margin;   // 4.25 mm on a 76 mm board
hdr_from_A_edge     = A_hole_from_edge + 14*pitch;
row6_from_back_edge = (board_w - 5*pitch)/2;
hdr_from_back_edge  = row6_from_back_edge + 3.5*pitch;
board_x0 = hdr_x - hdr_from_A_edge;               // about 2.2 from the device end
board_y0 = hdr_y - hdr_from_back_edge;            // about 0.8 from the back face

/* [Shell] */
wall     = 1.2;
end_wall = 1.6;      // jack end
top      = 1.6;
back_out = 1.2;      // the back wall sits just outside the back face (the board nearly reaches it)
back_drop = 2.0;     // and runs this far down the back face
slip     = 0.15;     // plate to cover
fit      = 0.2;      // board to cover
clip_h   = 0.8;      // groove round the plate edge that the cover's clips catch
clip_in  = 0.45;
web_t    = 1.0;      // floor under the board is thinner, to clear the solder joints underneath
ledge    = 1.2;      // the board's edges rest on the full-thickness floor this far in
/* [Screws] */
dev_screw_x = [28, 56];   // the device's back-face M2 inserts, 4 mm below the top edge
dev_screw_z = -4.0;
tab_w       = 8.0;
tab_drop    = 7.0;        // cover tabs reach this far down the back face
m2_clear    = 2.3;
m2_head     = 4.0;
m2_pilot    = 1.7;
m2_csk      = 4.0;        // flat-head diameter
boss_d      = 4.2;
$fn = 56;

floor_t = header_gap - 0.1;          // never thicker than the header spacer
z_btop  = header_gap + board_t;
cov_h   = z_btop + parts_h + top;
// cover outline and inside
jack_x = board_x0 + jack_front;       // jack front face
cx0 = jack_x + jack_proud;            cx1 = dev_l;
cy0 = -back_out;    cy1 = dev_t;
ix0 = cx0 + end_wall;  ix1 = cx1 - wall;
iy0 = board_y0 - fit;  iy1 = cy1 - wall;
jack_y = board_y0 + board_w/2;
clip_z = floor_t/2;

module plate() {
  difference() {
    translate([cx0, iy0 + slip, 0]) cube([ix1 - cx0 - slip, iy1 - iy0 - 2*slip, floor_t]);
    // pocket under the board for the solder joints (the board's edges still rest on the floor)
    difference() {
      translate([max(board_x0, cx0) + ledge, board_y0 + ledge, web_t]) cube([board_x0 + board_l - max(board_x0, cx0) - 2*ledge, board_w - 2*ledge, floor_t]);
      for (x = lego_x) translate([x, lego_y, 0]) cylinder(d=6.2, h=floor_t);   // solid round the posts
    }
    // header slot
    translate([hdr_x - 9.3, hdr_y - 2.95, -1]) cube([18.6, 5.9, floor_t + 2]);
    // groove along the long edges for the cover's clips
    for (y = [iy0 + slip, iy1 - slip]) translate([cx0 - 1, y - clip_in, clip_z - clip_h/2]) cube([ix1 - cx0 + 1, 2*clip_in, clip_h]);
    // countersunk holes for the two screws up into the cover
    for (p = end_screws()) translate([p[0], p[1], 0]) {
      translate([0, 0, -1]) cylinder(d=m2_clear, h=floor_t + 2);
      translate([0, 0, -0.01]) cylinder(d1=m2_csk, d2=m2_clear, h=(m2_csk - m2_clear)/2);
    }
  }
  for (x = lego_x) translate([x, lego_y, 0]) post();
}
function end_screws() = let(x = (board_x0 + board_l + fit + ix1)/2) [[x, 5], [x, 17.5]];

module post() {
  // chamfer filler for the hole's 6.2 mm mouth
  translate([0, 0, -0.9]) cylinder(d1=post_d, d2=root_d, h=0.9);
  difference() {
    intersection() {
      union() {
        translate([0, 0, -post_len + 0.6]) cylinder(d=post_d, h=post_len - 0.6 + 0.01);
        translate([0, 0, -post_len]) cylinder(d1=post_d - 1.0, d2=post_d, h=0.6);   // lead-in tip
        // click bead
        translate([0, 0, -bead_z - 0.5]) cylinder(d1=post_d, d2=bead_d, h=0.5);
        translate([0, 0, -bead_z]) cylinder(d1=bead_d, d2=post_d, h=1.0);
      }
      translate([-5, -post_flats/2, -post_len - 1]) cube([10, post_flats, post_len + 1]);   // flats front and back
    }
    // split across x, so the halves squeeze toward each other along the device
    translate([-post_slot/2, -5, -post_len - 1]) cube([post_slot, 10, slot_len + 1]);
  }
}

module cover() {
  win_top = z_btop + jack_body_h + 0.3;
  difference() {
    union() {
      translate([cx0, cy0, 0]) cube([cx1 - cx0, cy1 - cy0, cov_h]);
      // short lip down the back face
      translate([cx0, cy0, -back_drop]) cube([cx1 - cx0, back_out, back_drop + 0.01]);
      // screw tabs down the back face, into the device's brass inserts
      for (x = dev_screw_x) translate([x - tab_w/2, -2.0, -tab_drop]) cube([tab_w, 2.0 + 0.01, tab_drop + 0.01]);
    }
    // inside, open at the bottom
    translate([ix0, iy0, -1]) cube([ix1 - ix0, iy1 - iy0, cov_h - top + 1]);
    // jack end: open for the board's end and the plate, and for the jack body above them
    translate([cx0 - 1, iy0, -1]) cube([end_wall + 2, iy1 - iy0, z_btop + 0.3 + 1]);
    translate([cx0 - 1, jack_y - jack_body_w/2 - 0.3, -1]) cube([end_wall + 2, jack_body_w + 0.6, win_top + 1]);
    // slits beside the clips so the long walls can flex
    for (x = clip_xs()) for (dx = [-5.5, 5.5]) for (y = [cy0 - 1, iy1 - 1])
      translate([x + dx - 0.4, y, -back_drop - 1]) cube([0.8, (y < 0 ? back_out + fit + 0.81 : wall) + 2, back_drop + 1 + floor_t + 2.5]);
    // screw holes in the tabs, with a seat for the pan head
    for (x = dev_screw_x) translate([x, 0, dev_screw_z]) rotate([90, 0, 0]) {
      translate([0, 0, -1]) cylinder(d=m2_clear, h=4);
    }
  }
  // clips that catch the plate's groove: flat on top, ramp underneath
  for (x = clip_xs()) {
    translate([x - 4.5, iy0, clip_z]) clip(1);
    translate([x - 4.5, iy1, clip_z]) clip(-1);
  }
  // bosses at the far end for the screws coming up through the plate
  for (p = end_screws()) translate([p[0], p[1], floor_t + 0.05]) difference() {
    cylinder(d=boss_d, h=cov_h - floor_t - 0.1);
    translate([0, 0, -1]) cylinder(d=m2_pilot, h=cov_h - floor_t - top - 0.6 + 1);
  }
  // posts that hold the board down: Z-end corners and the empty corners by column A
  for (p = [[board_x0 + board_l - 2, board_y0 + 2], [board_x0 + board_l - 2, board_y0 + board_w - 2],
            [ix0 + 1.5, board_y0 + 1.6], [ix0 + 1.5, board_y0 + board_w - 1.6]])
    translate([p[0], p[1], z_btop]) cylinder(d=2.8, h=parts_h + 0.5);
}
function clip_xs() = [14, 70];

module clip(dir) {
  // dir = 1: on the back wall pointing +y; -1: on the screen wall pointing -y
  d = clip_in - 0.05;
  rotate([90, 0, 90]) linear_extrude(9)
    polygon(dir > 0 ? [[0, clip_h/2], [d, clip_h/2], [0, -clip_h/2 - 0.6]]
                    : [[0, clip_h/2], [-d, clip_h/2], [0, -clip_h/2 - 0.6]]);
}

// The design is drawn in a mirrored working frame; real() turns it into the part that
// fits the real device with the jack on the chosen side.
module real() { if (jack_side == "left") mirror([1, 0, 0]) children(); else children(); }

if (part == "plate") real() translate([0, 0, floor_t]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) plate();   // top face down, posts up
else if (part == "cover") real() translate([0, 0, cov_h]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) cover();
else if (part == "both") real() { plate(); translate([0, 32, 0]) cover(); }
