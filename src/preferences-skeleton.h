// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_PREFERENCES_SKELETON_H
#define SEEN_PREFERENCES_SKELETON_H

#include "inkscape-version.h"

// FIXME why is this here?
#ifdef N_
#undef N_
#endif
#define N_(x) x

/* The root's "version" attribute describes the preferences file format version.
 * It should only increase when a backwards-incompatible change is made,
 * and special handling has to be added to the preferences class to update
 * obsolete versions the user might have. */
static const char preferences_skeleton[] =
    R"=====(
<linea version="1">
  <group id="window">
  </group>
  <group id="fullscreen">
  </group>
  <group id="focus">
  </group>

  <group id="template">
    <group
       id="base"
       pagecolor="#ffffff"
       deskcolor="#d1d1d1"
       pagecheckerboard="0"
       bordercolor="#000000"
       borderopacity="0.1"
       pageshadow="2" />
  </group>

  <group id="tools" bounding_box="0">

    <group id="shapes" style="fill-rule:evenodd;" selcue="1" gradientdrag="1">
      <eventcontext id="rect" style="fill:blue;" usecurrent="rect"/>
      <eventcontext id="arc" style="fill:red;" end="0" start="0" usecurrent="arc"/>
      <eventcontext id="star" magnitude="5" style="fill:yellow;" usecurrent="star"/>
      <eventcontext id="polygon" magnitude="5" style="fill:orange;" usecurrent="polygon"/>
      <eventcontext id="spiral" style="fill:none;stroke:black" expansion="1" usecurrent="spiral"/>
    </group>

    <group id="freehand"
         style="fill:none;stroke:black;stroke-opacity:1;stroke-linejoin:miter;stroke-linecap:butt;">
      <eventcontext id="pencil" tolerance="15.0" selcue="1" style="stroke-width:1px;" usecurrent="path" average_all_sketches="1"/>
      <eventcontext id="pen" mode="drag" selcue="1" style="stroke-width:1px;" usecurrent="path"/>
    </group>

    <eventcontext id="calligraphic" style="fill:black;fill-opacity:1;fill-rule:nonzero;stroke:none;"
                       mass="2" angle="30" width="15.118" thinning="10" flatness="-90" cap_rounding="0.0" usecurrent="path"
                       tracebackground="0" usepressure="1" usetilt="0" keep_selected="1" abs_width="1" unit="mm">

      <group id="preset">
        <group id="cp0" name="Dip pen" mass="2" wiggle="0.0" angle="30.0" thinning="10" tremor="0.0" flatness="-90" cap_rounding="0.0" tracebackground="0" usepressure="1" usetilt="1" />
        <group id="cp1" name="Marker" mass="2" wiggle="0.0" angle="90.0" thinning="0.0" tremor="0.0" flatness="0.0" cap_rounding="1.0" tracebackground="0" usepressure="0" usetilt="0" />
        <group id="cp2" name="Brush" mass="2" wiggle="25" angle="45.0" thinning="-40" tremor="0.0" flatness="16" cap_rounding=".1" tracebackground="0" usepressure="1" usetilt="1" />
        <group id="cp3" name="Wiggly" usetilt="1" tracebackground="0" usepressure="1" cap_rounding="0.1" flatness="16" tremor="18" thinning="-30" angle="30" wiggle="50" mass="0" />
        <group id="cp4" name="Splotch" width="100" usetilt="1" tracebackground="0" usepressure="0" cap_rounding="1" flatness="0" tremor="10" thinning="30" angle="30" wiggle="0" mass="0" />
        <group id="cp5" name="Tracing" width="50" mass="0" wiggle="0.0" angle="0.0" thinning="0.0" tremor="0.0" flatness="0" cap_rounding="0.0" tracebackground="1" usepressure="1" usetilt="1"/>
      </group>
    </eventcontext>

    <eventcontext id="eraser" mode="1" style="fill:#ff0000;fill-opacity:1;fill-rule:nonzero;stroke:none;"
                       mass="3.00" angle="30" width="10" thinning="0.1" flatness="0.0" cap_rounding="1.4" usecurrent="0"
                       tracebackground="0" usepressure="1" usetilt="0">
    </eventcontext>

    <eventcontext id="lpetool" mode="drag" style="fill:#ff0000;fill-opacity:1;fill-rule:nonzero;stroke:none;">
    </eventcontext>

    <eventcontext id="text"  usecurrent="text" gradientdrag="1" use_svg2="1"
                  style="fill:black;fill-opacity:1;line-height:1.25;stroke:none;font-family:sans-serif;font-style:normal;font-weight:normal;font-size:40px;" selcue="1"/>

    <eventcontext id="nodes" selcue="1" gradientdrag="1"
      pathflash_enabled="1" pathflash_timeout="500" show_handles="1" show_outline="0"
      single_node_transform_handles="0" show_transform_handles="0" live_outline="1" live_objects="1" edit_clipping_paths="0" edit_masks="0" />
    <eventcontext id="marker" selcue="1" gradientdrag="1" />
    <eventcontext id="tweak" selcue="0" gradientdrag="0" width="0.2" force="0.2" fidelity="0.5" usepressure="1" style="fill:red;stroke:none;" usecurrent="1"/>
    <eventcontext id="spray" selcue="1" gradientdrag="0" usepressure="1" width="15" population="70" mode="1" rotation_variation="0" scale_variation="0" standard_deviation="70" mean="0"/>
    <eventcontext id="gradient" selcue="1"/>
    <eventcontext id="mesh" selcue="1"/>
    <eventcontext id="zoom" selcue="1" gradientdrag="0"/>
    <eventcontext id="dropper" selcue="1" gradientdrag="1" pick="1" setalpha="1"/>
    <eventcontext id="select" gradientdrag="0" />
    <eventcontext id="connector" style="fill:none;fill-rule:evenodd;stroke:black;stroke-opacity:1;stroke-linejoin:miter;stroke-width:1px;stroke-linecap:butt;" selcue="1"/>
    <eventcontext id="paintbucket" style="fill:#a0a0a0;stroke:none;" usecurrent="1"/>
    <group
       id="geometric"
       mode="drag" />
  </group>

  <group id="colorselector" page="HSL">
    <group id="plate" gamut="p3" srgb-line="1" p3-line="1" />
  </group>

  <group id="dialogs">
    <group id="align"/>
    <group id="xml" />
    <group id="preferences"/>
    <group id="gradienteditor"/>
    <group id="export" default="">
      <group id="exportarea"/>
      <group id="defaultxdpi"/>
    </group>
    <group id="save_as" default="" path="" use_current_dir="1"/>
    <group id="save_copy" default="" path=""/>
    <group id="import" forcexdpi="1" ask="1" ask_svg="1" link="link" scale="optimizeSpeed">
      <group id="defaultxdpi" value="0"/>
    </group>
    <group id="clonetiler" dotrace="0" />
  </group>

  <group id="options"
     panel-border="1"
     rotationlock="1">
    <group id="renderingcache" size="64" />
    <group id="rendering" request_opengl="1"  />
    <group id="threading" numthreads="0"  />
    <group id="highlightoriginal" value="1" />
    <group id="relinkclonesonduplicate" value="0" />
    <group id="switchonextinput" value="0" />
    <group id="useextinput" value="1" />
    <group id="nudgedistance" value="1px"/>
    <group id="rotationsnapsperpi" value="12.0"/>
    <group id="cursortolerance" value="8.0"/>
    <group id="dragtolerance" value="4.0"/>
    <group id="grabsize" value="8"/>
    <group
       id="displayprofile"
       colorspace=""
       enable="0"
       intent="0"
       uri="" />
    <group id="savewindowgeometry" value="0"/>
    <group id="defaultoffsetwidth" value="1px"/>
    <group id="defaultscale" value="1px"/>
    <group id="maxrecentdocuments" value="36"/>
    <group id="zoomincrement" value="1.414213562"/>
    <group id="zoomcorrection" value="1.0" />
    <group id="keyscroll" value="15"/>
    <group id="wheelscroll" value="40"/>
    <group id="spacebarpans" value="1"/>
    <group id="scrollingacceleration" value="0.4"/>
    <group id="snapdelay" value="0"/>
    <group id="snapweight" value="0.5"/>
    <group id="snapclosestonly" value="0"/>
    <group id="snapindicator" value="1"/>
    <group id="autoscrollspeed" value="0.7"/>
    <group id="autoscrolldistance" value="10"/>
    <group id="simplifythreshold" value="0.002"/>
    <group id="bitmapeditor" value="gimp"/>
    <group id="svgeditor" value="linea"/>
    <group id="defaultwindowsize" value="2" />
    <group id="preservetransform" value="0"/>
    <group id="defaulttemplate" value="1"/>
    <group id="clonecompensation" value="1"/>
    <group id="cloneorphans" value="0"/>
    <group id="stickyzoom" value="0"/>
    <group id="selcue" value="1"/>
    <group id="transform" stroke="0" rectcorners="0" pattern="0" gradient="1" />
    <group id="dash" scale="1" />
    <group id="kbselection" inlayer="1" onlyvisible="1" onlysensitive="1" />
    <group id="selection" layerdeselect="1" />
    <group id="createbitmap"/>
    <group id="compassangledisplay" value="0"/>
    <group id="middlemousezoom" value="1"/>
    <group id="maskobject" topmost="1" remove="1"/>
    <group id="blurquality" value="0"/>
    <group id="filterquality" value="1"/>
    <group id="autosave" enable="1" interval="10" path="" max="50"/>

    <group id="wireframecolors"
           default="#000000ff"
           onlight="#000000ff"
           ondark="#ffffffff"
           images="#ff0000ff"
           clips="#00ff00ff"
           masks="#0000ffff"/>
    <group id="svgoutput"
           disable_optimizations="0"
           rgb_hex_colors="1"
           numericprecision="10"
           minimumexponent="-8"
           inlineattrs="1"
           indent="2"
           pathstring_format="2"
           forcerepeatcommands="0"
           incorrect_attributes_warn="1"
           incorrect_attributes_remove="0"
           incorrect_style_properties_warn="1"
           incorrect_style_properties_remove="0"
           style_defaults_warn="1"
           style_defaults_remove="0"
           check_on_reading="0"
           check_on_editing="0"
           check_on_writing="0"
           sort_attributes="0"/>
    <group id="externalresources">
      <group id="xml"
           allow_net_access="0"/>
    </group>
    <group id="forkgradientvectors" value="1"/>
    <group id="grids"
      no_emphasize_when_zoomedout="0">
      <group id="xy"
             origin_x="0.0"
             origin_y="0.0"
             spacing_x="1.0"
             spacing_y="1.0"
             empspacing="5"
             dotted="0"
             behinddrawing="0"/>
      <group id="axonom"
             origin_x="0.0"
             origin_y="0.0"
             spacing_y="1.0"
             angle_x="30.0"
             angle_z="30.0"
             empspacing="5"
             behinddrawing="0"/>
      <group id="modular"
             origin_x="0.0"
             origin_y="0.0"
             spacing_x="100.0"
             spacing_y="100.0"
             gapx="10"
             gapy="10"
             marginx="0"
             marginy="0"
             behinddrawing="0"/>
    </group>
    <group
       id="font"
       unitType="2" />
  </group>

  <group
     id="extensions"
     org.inkscape.output.png.inkscape.png_bitdepth="99"
     org.inkscape.output.png.inkscape.png_compression="6"
     org.inkscape.output.png.inkscape.png_antialias="2" />

  <group id="desktop" style="fill:green">
    <group
       width="640"
       height="480"
       x="0"
       y="0"
       maximized="1"
       fullscreen="0"
       id="geometry" />
  </group>

  <group
     id="toolbox">
    <!--  simplesnap="1" commented out to let initial setup run -->
  </group>

  <group id="debug">
  </group>

  <group id="ui"
    language=""/>

  <group
     id="live_effects" />

  <group
     id="theme" />

</linea>
)=====";

#define PREFERENCES_SKELETON_SIZE (sizeof(preferences_skeleton) - 1)

// Raw string literal cannot contain translatable strings. Fortunately, we only translate
// calligraphy presets.
// Note: actual translation is done in CalligraphyToolbar::build_presets_list(), we just
// mark the strings as translatable here (see GitLab issue 128):
Glib::ustring calligraphy_name_array[] = {_("Dip pen"), _("Marker"),   _("Brush"),
                                          _("Wiggly"),  _("Splotchy"), _("Tracing")};

#endif /* !SEEN_PREFERENCES_SKELETON_H */
