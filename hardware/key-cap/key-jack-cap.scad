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
//   HARDWARE: two M2 screws up through the plate into heat-set inserts in the cover at the
//          far end make plate, board and cover one unit, so it comes off in one piece.
//          No clips: the halves just sit together until screwed. Two M2 screws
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
// PETG or PLA. The plate and cover are held by screws, not clips.
// Hardware: 2 M2 heat-set inserts (M2 x 3, 3.2 mm OD) pressed into the cover's bosses;
// 2 x M2 x 5 flat-head (countersunk) screws up through the plate into them; 2 x M2 x 5
// pan-head screws through the cover tabs into the device's own brass inserts.

part = "both";
// Which end the jack sticks out of, looking at the screen with the top edge up.
// "left" matches the protoboard layout drawing (column A on the left, row 1 nearest you).
jack_side = "left";

/* [Measure these] */
board_l     = 76.4;  // board length after trimming the A end (measured 76.41)
board_w     = 19.0;  // measured 18.96
board_t     = 1.6;
header_gap  = 2.5;   // board underside above the device's top edge: the header spacer
parts_h     = 7.0;   // tallest part above the board (the jack body) plus room
jack_d      = 6.5;
jack_body_w = 10.2;  // jack body width across the board
jack_body_h = 5.2;   // jack body height above the board
jack_front  = -2.0;  // jack front face behind the board's cut edge (negative if it overhangs; measured 2.0 over)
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
// Plain locating pins: a close sliding fit with no bead and no split, so they take out
// the wobble without anything to snap. The header and the two back screws hold the cap.
// M5Stack's own caps have no posts at all, so set use_posts = false to leave them off.
use_posts  = true;
post_d     = 4.72;   // bore is 4.85
post_flats = 4.10;   // flats are 4.22 apart
post_len   = 6.0;    // stops short of the bottom of the 7 mm hole
root_d     = 6.0;    // fillet at the root, sits in the hole's chamfered mouth

/* [Board placement] */
pitch = 2.54;
// A 2 x 8 cm board has 28 hole columns with about 5.7 mm of margin at each end. After
// trimming the jack end to 76.4 mm overall, the nearest hole column sits about 2.1 mm
// from the cut edge (measured build: header in the 14th column from it, K to Q).
A_hole_from_edge    = 2.1;
hdr_from_A_edge     = A_hole_from_edge + 14*pitch;
row6_from_back_edge = (board_w - 5*pitch)/2;
hdr_from_back_edge  = row6_from_back_edge + 3.5*pitch;
board_x0 = hdr_x - hdr_from_A_edge;               // about 4.3 from the device end
board_y0 = hdr_y - hdr_from_back_edge;            // about 0.8 from the back face

/* [Shell] */
wall     = 1.2;
end_wall = 1.6;      // jack end
top      = 1.6;
back_out = 1.2;      // the back wall sits just outside the back face (the board nearly reaches it)
back_drop = 1.5;     // and runs this far down the back face (clear of the screw heads)
slip     = 0.25;     // plate to cover, all round (no clips: the screws hold them together)
fit      = 0.2;      // board to cover
web_t    = 1.0;      // floor under the board is thinner, to clear the solder joints underneath
ledge    = 1.2;      // the board's edges rest on the full-thickness floor this far in
/* [Screws] */
// M5Stack's caps fix to the device with two tabs that drop into slots in the top edge.
// From M5Stack's CardputerZero model: each slot is centred 14 mm in from its end, open
// to the top and the back face, 4.56 mm wide at the back tapering to 4.2 mm, 5.65 mm
// deep, and ends 11.85 mm in at a boss holding a small M2 insert 3.7 mm below the top.
// The tab sits against that boss; an M2 x 6 screw goes in from the back, down the slot,
// through the tab into the insert.
pocket_tabs   = true;
pocket_tab_x  = [14, 70];   // tab centres along the device
pocket_tab_y  = 8.6;        // back face to the tab's back face (it stops just short of the boss at 11.85)
pocket_tab_t  = 3.0;        // tab thickness (front to back)
pocket_tab_w  = 3.7;        // tab width along the device (slot is 4.2 here, rounding off at the bottom)
pocket_tab_drop = 5.5;      // how far it reaches below the top edge (slot floor 5.65)
pocket_tab_hole_z = -3.7;   // hole centre below the top edge
pocket_tab_hole = 2.2;      // M2 clearance
pocket_tab_slot = 0;        // extra hole height, if your holes land a little off
// The device also has two large M2 brass inserts on the back face. Older versions of
// this cap screwed tabs on the cover into those; set back_tabs = true to keep them.
back_tabs   = false;
dev_screw_x = [28, 56];   // the device's back-face M2 inserts, 4 mm below the top edge
dev_screw_z = -4.0;
tab_w       = 8.0;
tab_drop    = 7.0;        // cover tabs reach this far down the back face
m2_clear    = 2.3;
m2_head     = 4.0;
m2_csk      = 4.0;        // flat-head diameter
// M2 heat-set inserts in the cover's two bosses at the far end (the usual M2 x 3,
// 3.2 mm outside). Set insert_hole to the hole size your inserts ask for.
insert_hole = 3.2;
insert_len  = 3.0;
boss_d      = 5.0;
$fn = 56;

floor_t = header_gap - 0.1;          // never thicker than the header spacer
z_btop  = header_gap + board_t;
cov_h   = z_btop + parts_h + top;
// cover outline and inside
jack_x = board_x0 + jack_front;       // jack front face
// The board's far end reaches about 80.7 mm, so the far end of the cover runs a little past
// the device's end to make room for the two screw bosses.
cx0 = jack_x + jack_proud;            cx1 = max(dev_l, end_screws()[0][0] + boss_d/2 + wall - 0.2);   // wall clears the insert bores, plate covers the screw holes
cy0 = -back_out;    cy1 = dev_t;
ix0 = cx0 + end_wall;  ix1 = cx1 - wall;
iy0 = board_y0 - fit;  iy1 = cy1 - wall;
jack_y = board_y0 + board_w/2;

module plate() {
  difference() {
    translate([cx0, iy0 + slip, 0]) cube([ix1 - cx0 - slip, iy1 - iy0 - 2*slip, floor_t]);
    // pocket under the board for the solder joints (the board's edges still rest on the floor)
    difference() {
      translate([max(board_x0, cx0) + ledge, board_y0 + ledge, web_t]) cube([board_x0 + board_l - max(board_x0, cx0) - 2*ledge, board_w - 2*ledge, floor_t]);
      for (x = lego_x) translate([x, lego_y, 0]) cylinder(d=6.2, h=floor_t);   // solid round the posts
      if (pocket_tabs) for (x = pocket_tab_x)                                  // and round the tab roots
        translate([x - pocket_tab_w/2 - 1, pocket_tab_y - 1, 0]) cube([pocket_tab_w + 2, pocket_tab_t + 2, floor_t]);
    }
    // header slot
    translate([hdr_x - 9.3, hdr_y - 2.95, -1]) cube([18.6, 5.9, floor_t + 2]);
    // countersunk holes for the two screws up into the cover
    for (p = end_screws()) translate([p[0], p[1], 0]) {
      translate([0, 0, -1]) cylinder(d=m2_clear, h=floor_t + 2);
      translate([0, 0, -0.01]) cylinder(d1=m2_csk, d2=m2_clear, h=(m2_csk - m2_clear)/2);
    }
  }
  if (use_posts) for (x = lego_x) translate([x, lego_y, 0]) post();
  if (pocket_tabs) for (x = pocket_tab_x) pocket_tab(x);
}

module pocket_tab(x) {
  r = 1.6;   // rounded bottom corners, to follow the slot's rounded floor
  translate([x, pocket_tab_y, 0]) difference() {
    hull() {
      translate([-pocket_tab_w/2, 0, -0.01]) cube([pocket_tab_w, pocket_tab_t, 0.02]);
      for (sx = [-1, 1]) translate([sx*(pocket_tab_w/2 - r), 0, -pocket_tab_drop + r]) rotate([-90, 0, 0]) cylinder(r=r, h=pocket_tab_t);
    }
    // slotted hole, front to back
    hull() for (dz = [-pocket_tab_slot/2, pocket_tab_slot/2])
      translate([0, -1, pocket_tab_hole_z + dz]) rotate([-90, 0, 0]) cylinder(d=pocket_tab_hole, h=pocket_tab_t + 2);
  }
}
// Far end, between the board's end and the end wall; the bosses merge into the wall.
function end_screws() = let(x = board_x0 + board_l + fit + boss_d/2) [[x, 5], [x, 17.5]];

module post() {
  // chamfer filler for the hole's 6.2 mm mouth
  translate([0, 0, -0.9]) cylinder(d1=post_d, d2=root_d, h=0.9);
  intersection() {
    union() {
      translate([0, 0, -post_len + 0.8]) cylinder(d=post_d, h=post_len - 0.8 + 0.01);
      translate([0, 0, -post_len]) cylinder(d1=post_d - 1.2, d2=post_d, h=0.8);   // lead-in tip
    }
    translate([-5, -post_flats/2, -post_len - 1]) cube([10, post_flats, post_len + 1]);   // flats front and back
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
      if (back_tabs) for (x = dev_screw_x) translate([x - tab_w/2, -2.0, -tab_drop]) cube([tab_w, 2.0 + 0.01, tab_drop + 0.01]);
    }
    // inside, open at the bottom
    translate([ix0, iy0, -1]) cube([ix1 - ix0, iy1 - iy0, cov_h - top + 1]);
    // jack end: open for the board's end and the plate, and for the jack body above them
    translate([cx0 - 1, iy0, -1]) cube([end_wall + 2, iy1 - iy0, z_btop + 0.3 + 1]);
    translate([cx0 - 1, jack_y - jack_body_w/2 - 0.3, -1]) cube([end_wall + 2, jack_body_w + 0.6, win_top + 1]);
    // room in the end wall for the flat heads, which reach past the plate's end
    for (p = end_screws()) translate([p[0], p[1], -1]) cylinder(d=m2_csk + 0.4, h=floor_t + 1);
    // screw holes in the tabs, with a seat for the pan head
    for (x = dev_screw_x) translate([x, 0, dev_screw_z]) rotate([90, 0, 0]) {
      translate([0, 0, -1]) cylinder(d=m2_clear, h=4);
    }
  }
  // bosses at the far end, down to the plate, each with a heat-set insert pressed in
  // from below; the screws come up through the plate into them
  for (p = end_screws()) translate([p[0], p[1], floor_t + 0.05]) difference() {
    cylinder(d=boss_d, h=cov_h - floor_t - 0.1);
    translate([0, 0, -1]) cylinder(d=insert_hole, h=insert_len + 0.5 + 1);       // insert
    translate([0, 0, -1]) cylinder(d=m2_clear, h=insert_len + 2.5 + 1);          // room for the screw tip
  }
  // posts that hold the board down: Z-end corners and the empty corners by column A
  for (p = [[board_x0 + board_l - 2, board_y0 + 2], [board_x0 + board_l - 2, board_y0 + board_w - 2],
            [ix0 + 1.5, board_y0 + 1.6], [ix0 + 1.5, board_y0 + board_w - 1.6]])
    translate([p[0], p[1], z_btop]) cylinder(d=2.8, h=parts_h + 0.5);
}
// The design is drawn in a mirrored working frame; real() turns it into the part that
// fits the real device with the jack on the chosen side.
module real() { if (jack_side == "left") mirror([1, 0, 0]) children(); else children(); }

if (part == "plate") real() translate([0, 0, floor_t]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) plate();   // top face down, posts up
else if (part == "cover") real() translate([0, 0, cov_h]) rotate([180, 0, 0]) translate([0, -dev_t, 0]) cover();
else if (part == "both") real() { plate(); translate([0, 32, 0]) cover(); }
