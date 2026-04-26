//
// Created by Magnus Nordlander on 2023-10-31.
//

#ifndef ESPHOME_BIANCA_AUTOMATION_H
#define ESPHOME_BIANCA_AUTOMATION_H

#include "esphome/core/component.h"
#include "esphome/core/automation.h"
#include "Acaia.h"

namespace esphome {
    namespace acaia {
        template<typename... Ts>
        class AcaiaTareAction : public Action<Ts...> {
        public:
            explicit AcaiaTareAction(Acaia *acaia) : acaia_(acaia) {}

            void play(Ts... x) override { acaia_->sendTare(); }

        protected:
            Acaia *acaia_;
        };

        template<typename... Ts>
        class AcaiaResetTimerAction : public Action<Ts...> {
        public:
            explicit AcaiaResetTimerAction(Acaia *acaia) : acaia_(acaia) {}

            void play(Ts... x) override { acaia_->resetTimer(); }

        protected:
            Acaia *acaia_;
        };

        template<typename... Ts>
        class AcaiaStartTimerAction : public Action<Ts...> {
        public:
            explicit AcaiaStartTimerAction(Acaia *acaia) : acaia_(acaia) {}

            void play(Ts... x) override { acaia_->startTimer(); }

        protected:
            Acaia *acaia_;
        };

        template<typename... Ts>
        class AcaiaStopTimerAction : public Action<Ts...> {
        public:
            explicit AcaiaStopTimerAction(Acaia *acaia) : acaia_(acaia) {}

            void play(Ts... x) override { acaia_->stopTimer(); }

        protected:
            Acaia *acaia_;
        };

        // Trigger fired when the Acaia (Lunar 2021 etc.) reports a tare event,
        // whether the user pressed the tare button or the scale auto-tared in
        // brew mode. Both look identical at the BLE protocol layer.
        class AcaiaTareTrigger : public Trigger<> {
        public:
            explicit AcaiaTareTrigger(Acaia *acaia) {
                acaia->add_on_message_callback([this](AcaiaMessage msg) {
                    if (msg.type == AcaiaMessageType::tare_start_stop_reset
                        && msg.button == AcaiaButton::tare
                        && msg.has_weight) {
                        this->trigger();
                    }
                });
            }
        };
    }
}

#endif //ESPHOME_BIANCA_AUTOMATION_H
