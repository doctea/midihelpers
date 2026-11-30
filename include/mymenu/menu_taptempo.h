#pragma once

//#include "Config.h"
#ifdef ENABLE_SCREEN

#include "menu.h"
#include "menuitems.h"
#include "../bpm.h"

#include "../clock.h"

#include "../taptempo.h"

class TapTempoControl : public MenuItem {
    public:
        TapTempoTracker *taptempotracker = nullptr;
        TapTempoControl(const char *label, TapTempoTracker *taptempotracker) : MenuItem(label) {
            this->taptempotracker = taptempotracker;
        };

        virtual int display(Coord pos, bool selected, bool opened) override {
            //Serial.printf("positionindicator display for %s\n", label);
            tft->setCursor(pos.x,pos.y);
            header(this->label, pos, selected, opened);
            tft->setTextSize(2);

            tft->printf("Tap Estimate: %i\n", (int)taptempotracker->clock_tempo_estimate());
            tft->printf("Sample size: [%i/%u]\n", taptempotracker->get_num_samples(), taptempotracker->get_max_sample_size());
            tft->println(taptempotracker->is_tracking()?"Sensing.." : "Tap to start!");
            // stop before a row would spill past the usable height (eg into the help footer)
            for (int i = 0 ; i < taptempotracker->get_num_samples() ; i++) {
                if (tft->getCursorY() + tft->getRowHeight() > tft->height())
                    break;
                tft->printf("%i: %lu\n", i, taptempotracker->get_history_gap(i));
            }

            return tft->getCursorY();
        }

        #if ENABLE_MENU_CONTEXT_HELP
            // Select (button_right) taps, but only once opened; the knob/push do nothing here.
            virtual void describe_help(const MenuHelpContext &ctx, MenuHelpBuilder &help) override {
                help.set_name(this->get_label());
                if (ctx.item_state != HELP_ITEM_OPENED) return;
                help.hide(HELP_TURN);
                help.hide(HELP_PUSH);
                help.set(HELP_SELECT, "Tap");
                if (taptempotracker != nullptr && taptempotracker->is_tracking())
                    help.set_context("Sensing");
            }
        #endif

        /*
        virtual bool knob_left() override {
            if (clock_mode==CLOCK_INTERNAL)
                set_bpm(bpm_current-1);
            return true;
        }
        virtual bool knob_right() override {
            if (clock_mode==CLOCK_INTERNAL)
                set_bpm(bpm_current+1);
            return true;
        }
        */

        virtual bool button_right() override {
            taptempotracker->clock_tempo_tap();
            //messages_log_add(String("tapped! ") + String(taptempotracker->get_num_samples()));
            //messages_log_add(String("estimate=") + String(taptempotracker->clock_tempo_estimate()));
            return SELECT_DONTEXIT;
        }
};

#endif