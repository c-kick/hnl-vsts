// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Writes the plugin UI as an SVG file: preview <out.svg> [default|busy|grand|help|menu|save|look]
// The look is the one in the settings file of HNL_SETTINGS_DIR (preview.sh writes one per look).
#include <fstream>
#include <string>

#include "DistrhoUI.hpp"
#include "../Params.hpp"
#include "../Presets.hpp"
#include "../../../common/ui/Widgets.hpp"

int main(int argc, char** argv) {
    const std::string mode = argc > 2 ? argv[2] : "default";
    DISTRHO::UI* ui = DISTRHO::createUI();
    if (mode == "busy") {
        ui->parameterChanged(kMeterOutL, -9.5f);
        ui->parameterChanged(kMeterOutR, -10.4f);
        ui->parameterChanged(kMeterVoices, 6.0f);
        ui->parameterChanged(kTone, 25.0f);
        ui->parameterChanged(kDetune, 6.0f);
        ui->parameterChanged(kReverb, 28.0f);
        ui->parameterChanged(kDecay, 60.0f);
    }
    if (mode == "grand") {
        ui->parameterChanged(kVoice, 4.0f);
        ui->parameterChanged(kVelocity, 100.0f);
        ui->parameterChanged(kReverb, 22.0f);
        ui->parameterChanged(kMeterOutL, -12.5f);
        ui->parameterChanged(kMeterOutR, -11.8f);
        ui->parameterChanged(kMeterVoices, 4.0f);
        ui->parameterChanged(kMeterWheel, 40.0f); // the modulation wheel, partly up
        DISTRHO::MouseEvent click; // a key: E4
        click.pos.x = 86 + 16.5 * 710.0 / 36.0;
        click.pos.y = 390;
        ui->onMouse(click);
    }
    if (mode == "concert") {
        ui->parameterChanged(kVoice, 5.0f);
        ui->parameterChanged(kVelocity, 100.0f);
        ui->parameterChanged(kReverb, 100.0f);
    }
    if (mode == "help") {
        DISTRHO::MouseEvent click; // the ? button
        click.pos.x = UI_BASE_WIDTH - 52;
        click.pos.y = 26;
        ui->onMouse(click);
        DISTRHO::MouseEvent release = click;
        release.press = false;
        ui->onMouse(release);
        DISTRHO::MotionEvent move; // the width knob
        move.pos.x = 444;
        move.pos.y = 114;
        ui->onMotion(move);
    }
    if (mode == "look") {
        DISTRHO::MouseEvent click; // the cog
        click.pos.x = UI_BASE_WIDTH - 24;
        click.pos.y = 26;
        ui->onMouse(click);
    }
    if (mode == "menu") {
        DISTRHO::MouseEvent click; // the preset name
        click.pos.x = 612;
        click.pos.y = 26;
        ui->onMouse(click);
    }
    if (mode == "save") { // the name box, as after Save as... at the end of the preset list
        DISTRHO::MouseEvent click; // the preset name
        click.pos.x = 612;
        click.pos.y = 26;
        ui->onMouse(click);
        const int row = presets::list().count(); // Save as... follows the last preset
        // The last row stands in the last column, which is the one under the name (further columns lie to its left).
        click.pos.y = 44 + (row % hnl::ui::PresetBar::rowsPerColumn(row + 1)) * hnl::ui::PresetBar::kRow + 11;
        ui->onMouse(click);
    }
    ui->onNanoDisplay();
    std::ofstream out(argv[1]);
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << ui->getWidth() << "\" height=\"" << ui->getHeight()
        << "\" font-family=\"DejaVu Sans, Verdana, sans-serif\">\n" << ui->svg << "</svg>\n";
    delete ui;
    return 0;
}
