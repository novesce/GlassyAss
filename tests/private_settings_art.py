# SPDX-License-Identifier: GPL-3.0-only
"""Collect only opt-in static artwork. Never import layouts, code or fonts."""
from pathlib import Path
import re
import shutil
import sys
import xml.etree.ElementTree as ET

base = Path(sys.argv[1])
out = Path(sys.argv[2]) / 'drawable'
out.mkdir(parents=True, exist_ok=True)
for icon in ('ic_settings_nav', 'ic_function_nav',
             'ic_set_default', 'ic_page_transition', 'ic_hidden_apps_settings',
             'ic_app_library_settings', 'ic_change_app_name_settings', 'ic_appearance',
             'ic_force_reload_settings', 'ic_homescreen_style', 'ic_app_animation_settings',
             'ic_change_app_icon_settings', 'ic_language_settings',
             'ic_rec', 'ic_lang', 'ic_auto_start', 'ic_vibra',
             'ic_battery', 'ic_calculator', 'ic_camera_control', 'ic_dark_mode_off',
             'ic_flash_control_center', 'ic_microphone', 'ic_screen_record_alls',
             'ic_setting_control_center', 'ic_timer', 'ic_airplan', 'ic_bluetooth',
             'ic_data', 'ic_hotspot', 'ic_sync', 'ic_wifi_control_center',
             'ic_lock_rotate_off', 'ic_lock_rotate_out_off', 'ic_silent',
             'ic_add_control', 'ic_page_one', 'ic_page_music', 'ic_page_network',
             'ic_music', 'ic_sound_music'):
    root = ET.parse(base / 'drawable' / (icon + '.xml'))
    if root.getroot().tag != 'vector':
        raise ValueError(icon)
    for elem in list(root.iter()):
        if elem.tag not in ('vector', 'path', 'clip-path', 'group'):
            raise ValueError(icon)
        for key, value in list(elem.attrib.items()):
            if value.startswith('@'):
                if not re.fullmatch('@drawable/_[a-z0-9_]+', value):
                    raise ValueError(value)
                grad = ET.parse(base / 'drawable' / (value.split('/')[1]+'.xml')).getroot()
                if grad.tag!='gradient' or any(node.tag!='item' for node in grad):
                    raise ValueError(value)
                del elem.attrib[key]
                ET.SubElement(elem, '{http://schemas.android.com/aapt}attr',
                              name='android:'+key.split('}')[1]).append(grad)
    ET.register_namespace('android','http://schemas.android.com/apk/res/android')
    ET.register_namespace('aapt','http://schemas.android.com/aapt')
    root.write(out / ('local_'+icon+'.xml'),encoding='utf-8',xml_declaration=True)
for name in ('drawable-xhdpi/icon_logo_rounded.png', 'drawable-xxhdpi/ic_green_grid.png',
             'drawable/ic_settings_icon.webp',
             'drawable-xxhdpi/ic_bg_control_center.webp', 'drawable-xxhdpi/ic_postion_control_center.webp',
             'drawable-xxhdpi/ic_icon_custom.webp', 'drawable-xxhdpi/ic_next_black.png',
             'drawable-xxhdpi/ic_pre.png', 'drawable-xxhdpi/ic_play_control_center.png',
             'drawable-xxhdpi/ic_pause_control_center.png'):
    shutil.copyfile(base / name, out / ('local_'+Path(name).name))
