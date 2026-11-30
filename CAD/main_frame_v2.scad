// Autonomous Microplastic Cleaning Boat - main frame v2 (rough draft, refined)
// Units: mm.  OpenSCAD: F5 preview, F6 render, File > Export > STL.
// Coordinates: X across boat (0 = centerline), Y bow(0) -> stern(450), Z up (0 = top of hulls / frame underside).
// Values from README: boat 300 x 450, hulls 450 x 60 x 50.  Everything tagged (ASSUMED) is a placeholder.
//
// Set `part` to export a single printable piece:
//   "assembly" | "front_beam" | "electronics_deck" | "lid" | "motor_mount" | "sensor_mount" | "solar_post"
//   "cone" | "cone_cup" | "cone_saddle"
// Target printer: Bambu Lab H2S (~340 x 320 x 340 mm) - every part fits in one piece.

part = "assembly";
board_type = "uno";      // "uno" or "mega"  (ASSUMED - which Arduino?)
show_ghosts = true;      // translucent hulls / components for reference

// ---------- Boat (README) ----------
boat_w = 300; hull_l = 450; hull_w = 60; hull_h = 50;
hull_cx = boat_w/2 - hull_w/2;                // hull centerline offset = 120
inner_gap = boat_w - 2*hull_w;                // 180 open channel

// ---------- Frame ----------
t = 4;                    // plate thickness (ASSUMED)
wall = 2;                 // enclosure wall
beam_w = 40;              // beam depth in Y
front_beam_y = 60;        // ASSUMED
cone_zone_end = 330;      // channel stays open for cone/net between front beam and here
deck_y0 = cone_zone_end;  // electronics deck starts behind the cone zone
deck_l = hull_l - deck_y0;  // 120
m3 = 3.4; m3_head = 6.2;  // clearance hole / head diameter

// ---------- Electronics (ASSUMED sizes) ----------
function board_len(b) = b=="mega" ? 101.6 : 68.6;
function board_holes(b) = b=="mega"
    ? [[14,2.5],[15.3,50.7],[66.1,7.6],[66.1,35.5],[90.2,50.7],[96.5,2.5]]
    : [[14,2.5],[15.3,50.7],[66.1,7.6],[66.1,35.5]];
board_w = 53.4; standoff_h = 6; standoff_d = 7;
batt = [70, 40, 20];      // 2S/3S LiPo pack
driver = [45, 35, 12];    // motor driver / ESC
gap = 6;
enc_h = 38;               // enclosure interior height (ASSUMED)
enc_x0 = -hull_cx - hull_w/2 + 10;            // left inner edge of enclosure
enc_w = boat_w - 20;                          // 280
enc_l = deck_l - 10;                          // 110

// ---------- Motors (ASSUMED) ----------
motor_d = 28;             // motor can diameter (24 mm DC gearmotor ~ 28 mm w/ clamp ok)
motor_len = 50;

// ---------- Solar panel (ASSUMED) ----------
panel = [280, 160, 3];
post_h = 70;

module hulls() {
    color("lightblue", 0.35)
    for (s=[-1,1]) translate([s*hull_cx - hull_w/2, 0, -hull_h]) cube([hull_w, hull_l, hull_h]);
}

// Screw pad with countersunk M3 holes, bolts beam to hull top (screw into foam via PMF/plywood insert)
module hull_pad_holes(y0) {
    for (s=[-1,1], dy=[8, beam_w-8], dx=[-1,1])
        translate([s*hull_cx + dx*hull_w/4, y0+dy, -1]) cylinder(d=m3, h=t+2, $fn=24);
}

// Hollow-out pattern: triangular lightening cutouts to save filament but keep ribs
module lightening(w, l, ribs=4) {
    cell = w/ribs;
    for (i=[0:ribs-1])
        translate([i*cell + 6, 6, -1]) cube([cell-12, l-12, t+2]);
}

module front_beam() {
    difference() {
        union() {
            translate([-boat_w/2, front_beam_y, 0]) cube([boat_w, beam_w, t]);
            // stiffening rib along centerline underside-free top
            translate([-boat_w/2, front_beam_y+beam_w/2-2, t]) cube([boat_w, 4, 8]);
        }
        hull_pad_holes(front_beam_y);
        // cutouts in the span over the channel (keeps ribs)
        translate([-inner_gap/2, front_beam_y, 0])
            for (i=[0:2]) translate([i*(inner_gap/3)+6, 6, -1]) cube([inner_gap/3-12, beam_w-12, t+2]);
        // cone-collar strap slots (zip tie / strap to hold cone frame) on the channel side
        for (x=[-60,60]) translate([x-6, front_beam_y+beam_w-8, -1]) cube([12, 3, t+2]);
    }
}

module electronics_deck() {
    difference() {
        translate([-boat_w/2, deck_y0, 0]) cube([boat_w, deck_l, t]);
        hull_pad_holes(deck_y0 + 0);                       // front pad row
        hull_pad_holes(deck_y0 + deck_l - beam_w);         // rear pad row
        // cable pass-through to motors (left/right) and up to sensors (center)
        for (x=[-hull_cx, hull_cx]) translate([x, deck_y0+deck_l-14, -1]) cylinder(d=10, h=t+2, $fn=32);
        translate([0, deck_y0+14, -1]) cylinder(d=12, h=t+2, $fn=32);
    }
    // enclosure walls (lid screws into 4 corner bosses)
    translate([enc_x0, deck_y0+5, t]) enclosure_walls();
    // board / battery / driver mounts
    layout();
    // solar posts
    for (p = solar_post_positions()) translate([p[0], p[1], t]) solar_post();
}

module enclosure_walls() {
    difference() {
        cube([enc_w, enc_l, enc_h]);
        translate([wall, wall, -1]) cube([enc_w-2*wall, enc_l-2*wall, enc_h+2]);
        // wire exit slot on the bow side wall
        translate([enc_w/2-8, -1, 8]) cube([16, wall+2, 8]);
    }
    for (x=[4, enc_w-4], y=[4, enc_l-4]) translate([x, y, 0])
        difference() { cylinder(d=8, h=enc_h, $fn=24); translate([0,0,enc_h-12]) cylinder(d=2.6, h=13, $fn=20); }
}

module standoffs(holes) {
    for (h=holes) translate([h[0], h[1], 0]) difference() {
        cylinder(d=standoff_d, h=standoff_h, $fn=32);
        translate([0,0,-1]) cylinder(d=2.6, h=standoff_h+2, $fn=20);   // M3 self-tap
    }
}

// Left -> right: Arduino, battery cradle, driver board, all inside enclosure
module layout() {
    bl = board_len(board_type);
    x0 = enc_x0 + wall + 4;  y0 = deck_y0 + 5 + wall + 4;
    // Arduino
    translate([x0, y0, t]) {
        standoffs(board_holes(board_type));
        if (show_ghosts) %translate([0,0,standoff_h]) cube([bl, board_w, 1.6]);
    }
    // Battery cradle
    bx = x0 + bl + gap;
    translate([bx, y0, t]) {
        for (dx=[-2, batt[0]]) translate([dx, -2, 0]) cube([2, batt[1]+4, 12]);
        for (dy=[-2, batt[1]]) translate([-2, dy, 0]) cube([batt[0]+4, 2, 12]);
        // strap slots through the deck
        if (show_ghosts) %cube(batt);
    }
    // Driver board, mounted on 4 small pads
    dx = bx + batt[0] + gap + 4;
    translate([dx, y0, t]) {
        for (x=[3, driver[0]-3], y=[3, driver[1]-3]) translate([x,y,0]) cylinder(d=6, h=4, $fn=24);
        if (show_ghosts) %translate([0,0,4]) cube(driver);
    }
}

module lid() {
    // flat lid with lip; screws into the 4 corner bosses (M2.5/M3 self-tap)
    difference() {
        union() {
            cube([enc_w, enc_l, t]);
            translate([wall+0.4, wall+0.4, -3]) difference() {   // locating lip
                cube([enc_w-2*wall-0.8, enc_l-2*wall-0.8, 3]);
                translate([2,2,-1]) cube([enc_w-2*wall-4.8, enc_l-2*wall-4.8, 5]);
            }
        }
        for (x=[4, enc_w-4], y=[4, enc_l-4]) translate([x,y,-4]) cylinder(d=m3, h=t+6, $fn=24);
    }
}

function solar_post_positions() = [
    [-boat_w/2+15, deck_y0+15], [boat_w/2-15, deck_y0+15],
    [-boat_w/2+15, hull_l-15],  [boat_w/2-15, hull_l-15]
];
module solar_post() {
    difference() { cylinder(d=10, h=post_h, $fn=32); translate([0,0,post_h-14]) cylinder(d=2.6, h=15, $fn=20); }
}

// Stern motor mount: clamps a round motor can, bolts to the top of a hull at the stern
module motor_mount() {
    difference() {
        union() {
            cube([hull_w, 40, t]);                                           // base plate
            translate([hull_w/2 - (motor_d+8)/2, 30, 0]) cube([motor_d+8, 30, motor_d/2 + 8]); // cradle block
        }
        translate([hull_w/2, 28, motor_d/2 + 4]) rotate([-90,0,0]) cylinder(d=motor_d, h=40, $fn=64);
        for (dx=[-1,1], y=[8,32]) translate([hull_w/2+dx*hull_w/4, y, -1]) cylinder(d=m3, h=t+2, $fn=24);
        // strap slot over motor
        translate([hull_w/2 - (motor_d+8)/2 - 1, 42, motor_d/2 + 4 + motor_d/2 - 2]) cube([motor_d+10, 3, 6]);
    }
}

// HC-SR04 style ultrasonic holder (two 16 mm cups, 41 mm apart) mounted on the front beam
module sensor_mount() {
    difference() {
        union() {
            cube([50, 12, 24]);
            translate([-10, 0, 0]) cube([70, 12, t]);          // foot
        }
        for (x=[25-20.5, 25+20.5]) translate([x, -1, 12]) rotate([-90,0,0]) cylinder(d=16.4, h=14, $fn=48);
        for (x=[-5, 55]) translate([x, 6, -1]) cylinder(d=m3, h=t+2, $fn=24);
    }
}

// ---------- Collection cone (cross-flow filter, basking-shark style) ----------
// Built in its own print frame: axis = local Z, mouth at Z=0 (print mouth-down), tail at Z=cone_L.
// Local -Y is "up" in the boat. Side windows get 3D warp-knitted spacer fabric; the tail cup collects particles.
draft       = 22;                       // est. waterline depth below hull top (~1.2 kg boat)
cone_axis_z = -hull_h + draft;          // axis on the waterline -> lower half skims the surface layer
cone_r1 = 55;                           // mouth radius (110 mm mouth, fits 180 mm channel)
cone_r2 = 25;                           // tail radius
cone_L  = 190;                          // length
cone_t  = 3;                            // frame wall
cone_y0 = front_beam_y + beam_w + 5;    // mouth just behind the front beam
ring_w = 6; rib_w = 8; n_rings = 4; n_ribs = 8;
spigot_h = 15; cup_l = 30; fit = 0.3;
hanger_d = 10; hanger_t = 4;
hanger_span = 2*hull_cx;                // bar ends reach the hull centerlines
hanger_hole_x = hull_cx - 15;           // M3 holes land on the hull tops

function cr(z) = cone_r1 + (cone_r2 - cone_r1) * z / cone_L;

module cone_shell() {
    difference() {
        cylinder(h=cone_L, r1=cone_r1, r2=cone_r2, $fn=96);
        translate([0,0,-0.01]) cylinder(h=cone_L+0.02, r1=cone_r1-cone_t, r2=cone_r2-cone_t, $fn=96);
    }
}

module cone_frame() {
    difference() {
        union() {
            // rings + ribs cut from the shell; the gaps are the fabric windows
            intersection() {
                cone_shell();
                union() {
                    for (i=[0:n_rings-1]) translate([0,0,i*(cone_L-ring_w)/(n_rings-1)])
                        cylinder(h=ring_w, r=cone_r1+5, $fn=96);
                    for (i=[0:n_ribs-1]) rotate([0,0,i*360/n_ribs + 180/n_ribs])
                        translate([0,-rib_w/2,0]) cube([cone_r1+5, rib_w, cone_L]);
                }
            }
            // tail spigot for the removable collection cup
            translate([0,0,cone_L]) difference() {
                cylinder(h=spigot_h, r=cone_r2, $fn=96);
                translate([0,0,-1]) cylinder(h=spigot_h+2, r=cone_r2-cone_t, $fn=96);
            }
            // coarse debris grille across the mouth (keeps leaves/sticks out)
            intersection() {
                cylinder(h=3, r=cone_r1-1, $fn=96);
                for (x=[-cone_r1+15:25:cone_r1]) translate([x-1.5, -cone_r1, 0]) cube([3, 2*cone_r1, 3]);
            }
            // hanger bar: chord above the waterline, rests on both hull tops
            translate([-hanger_span/2, cone_axis_z - hanger_t, 0]) cube([hanger_span, hanger_t, hanger_d]);
        }
        // stitching holes along the ribs (sew fabric on with fishing line)
        for (i=[0:n_ribs-1], z=[ring_w+8:16:cone_L-ring_w-8])
            rotate([0,0,i*360/n_ribs + 180/n_ribs]) translate([cr(z)-cone_t-1, 0, z])
                rotate([0,90,0]) cylinder(d=1.8, h=cone_t+3, $fn=12);
        // hanger bolt holes (vertical in the boat)
        for (s=[-1,1]) translate([s*hanger_hole_x, cone_axis_z+1, hanger_d/2])
            rotate([90,0,0]) cylinder(d=m3, h=hanger_t+2, $fn=24);
        // cup lock-pin hole
        translate([0,0,cone_L+spigot_h/2]) rotate([0,90,0]) cylinder(d=2.2, h=2*cone_r2+2, center=true, $fn=16);
    }
}

// Removable collection cup: slides over the spigot, held by a 2 mm pin. End window gets fine fabric.
module cone_cup() {
    ri = cone_r2 + fit; ro = ri + 2.4; e = 2.4;
    difference() {
        cylinder(h=cup_l, r=ro, $fn=96);
        translate([0,0,-1]) cylinder(h=cup_l-e+1, r=ri, $fn=96);
        difference() {
            translate([0,0,cup_l-e-1]) cylinder(h=e+2, r=ri-4, $fn=96);
            for (a=[0,90]) rotate([0,0,a]) translate([-2, -ri, cup_l-e-2]) cube([4, 2*ri, e+4]);
        }
        translate([0,0,spigot_h/2]) rotate([0,90,0]) cylinder(d=2.2, h=2*ro+2, center=true, $fn=16);
    }
}

// Tail saddle: flat bar across the hull tops; zip ties through the slots hold the tail ring up.
module cone_saddle() {
    difference() {
        cube([hanger_span, 10, hanger_t]);
        for (s=[-1,1]) translate([hanger_span/2 + s*hanger_hole_x, 5, -1]) cylinder(d=m3, h=hanger_t+2, $fn=24);
        for (s=[-1,1]) translate([hanger_span/2 + s*(cone_r2+4) - 1.5, 2.5, -1]) cube([3, 5, hanger_t+2]);
    }
}

module cone_assembly() {
    translate([0, cone_y0, cone_axis_z]) rotate([-90,0,0]) {
        cone_frame();
        translate([0,0,cone_L]) cone_cup();
    }
    translate([-hanger_span/2, cone_y0 + cone_L - 10, 0]) cone_saddle();
}

module assembly() {
    if (show_ghosts) hulls();
    cone_assembly();
    front_beam();
    electronics_deck();
    // lid ghost
    translate([enc_x0, deck_y0+5, t+enc_h]) lid();
    // motors at stern
    for (s=[-1,1]) translate([s*hull_cx - hull_w/2, hull_l-40, 0]) motor_mount();
    // sensor on front beam centerline, facing bow
    translate([-25, front_beam_y-12+0.01, t]) sensor_mount();
    // solar panel ghost
    if (show_ghosts) %translate([-panel[0]/2, deck_y0+8, t+post_h]) cube(panel);
    // waterline reference plane
    if (show_ghosts) %translate([-boat_w/2-20, -20, cone_axis_z-0.5]) cube([boat_w+40, hull_l+40, 1]);
}

if (part=="assembly") assembly();
else if (part=="front_beam") front_beam();
else if (part=="electronics_deck") electronics_deck();
else if (part=="lid") mirror([0,0,1]) lid();            // flipped: flat top on the bed, lip up
else if (part=="motor_mount") motor_mount();
else if (part=="sensor_mount") sensor_mount();
else if (part=="solar_post") solar_post();
else if (part=="cone") cone_frame();          // print mouth-down, no supports
else if (part=="cone_cup") mirror([0,0,1]) cone_cup();  // flipped: closed end on the bed
else if (part=="cone_saddle") cone_saddle();
