#pragma once
#include <Preferences.h>
#include <esp_system.h>
#include "ms42_ota.h"
#include "ms42_wifi.h"
#include "ms42_wifi_recorder.h"

namespace Ms42App {
class WifiRecovery {
    enum class UsbStage { Idle, Ftdi, Host, Verify };
    UsbStage stage = UsbStage::Idle;
    bool enabled = true, restartRequested = false, retryRequested = false;
    bool persistent = false, trackingStable = false, ecuRetry = false;
    uint8_t ecuAttempts = 0, usbAttempts = 0;
    uint32_t due = 0, restartDue = 0, stableSince = 0, observedSamples = 0;
    uint32_t faultRecord = 0, usbHealthySince = 0;
    bool verifyingUsb = false;
    enum Fault : unsigned { UsbHost = 1, Requested = 2, Ftdi = 3, Transport = 4 };
    Fault usbFaultReason = UsbHost;
    bool storageReady = false;
    const char* phase = "waiting_usb";
    uint32_t attempt = 0, wait = 0;
    Preferences prefs;

    static uint32_t remaining(uint32_t now, uint32_t deadline) {
        const int32_t delta = int32_t(deadline - now);
        return delta > 0 ? uint32_t(delta) : 0;
    }

    unsigned resets() const { return faultRecord & 0xff; }
    unsigned savedReason() const { return (faultRecord >> 8) & 0xff; }

    bool save(unsigned reason, unsigned count) {
        const uint32_t entry = ((faultRecord + 0x10000u) & 0xffff0000u) | (reason << 8) | count;
        if (!storageReady || prefs.putUInt("fault", entry) != sizeof(entry)) return false;
        faultRecord = entry;
        return true;
    }

    void noteUsbFault(uint32_t now, Fault reason) {
        verifyingUsb = false;
        if (persistent) return;
        persistent = true;
        usbFaultReason = reason;
        restartDue = now + Ms42Wifi::restartDelay(resets());
        save(reason, resets());
    }

    void beginUsb(Ms42::Monitor& monitor, uint32_t now, bool ftdiFirst) {
        monitor.interruptTransport();
        Ms42Wifi::settle(monitor);
        stage = ftdiFirst ? UsbStage::Ftdi : UsbStage::Host;
        due = now + 4000;
        if (usbAttempts < 255) ++usbAttempts;
        ecuRetry = false;
        ecuAttempts = 0;
    }

public:
    void begin() {
        storageReady = prefs.begin("e46-recovery", false);
        if (storageReady) faultRecord = prefs.getUInt("fault");
        if (esp_reset_reason() == ESP_RST_POWERON) {
            if (resets()) save(savedReason(), 0);
        } else if (resets() && (savedReason() == UsbHost || savedReason() == Ftdi || savedReason() == Transport)) {
            persistent = true;
            usbFaultReason = Fault(savedReason());
            restartDue = millis() + Ms42Wifi::restartDelay(resets());
        }
    }

    bool command(Ms42::Monitor& monitor, Ms42::Command request, uint32_t now) {
        using Ms42::Command;
        if (Ms42Wifi::Ota::updating()) return false;
        if (request == Command::RetryLink) {
            enabled = true;
            retryRequested = true;
            return true;
        }
        if (request == Command::RestartMonitor) {
            restartRequested = true;
            due = now + 350;
            monitor.interruptTransport();
            Ms42Wifi::settle(monitor);
            return true;
        }
        if (restartRequested || (request != Command::Stop && !Ms42Wifi::Recorder::canStart()))
            return false;
        const bool accepted = Ms42Wifi::command(monitor, request, now);
        if (accepted) {
            enabled = request == Command::Live;
            ecuRetry = false;
            ecuAttempts = 0;
        }
        return accepted;
    }

    // Called before Monitor::poll so an unhealthy transport cannot schedule another request.
    void pollUsb(Ms42::Monitor& monitor) {
        Ms42Wifi::Ota::processUpdate(monitor, restartRequested);
        if (Ms42Wifi::Ota::updating()) return;
        using namespace UsbHostRuntime;
        const uint32_t now = millis();
        if (restartRequested) {
            if (!remaining(now, due) && Ms42Wifi::Recorder::flush(250)) {
                save(savedReason() ? savedReason() : Requested, resets());
                esp_restart();
            }
            // A storage failure must not make the user-initiated restart unavailable.
            if (uint32_t(now - due) < 0x80000000u && uint32_t(now - due) >= 2000) {
                save(savedReason() ? savedReason() : Requested, resets());
                esp_restart();
            }
            return;
        }

        if (retryRequested) {
            retryRequested = false;
            ecuRetry = false;
            ecuAttempts = 0;
            if (stage == UsbStage::Idle && healthy() && ftdi.ready() && !monitor.usbFault())
                monitor.retryEcu();
            else if (stage == UsbStage::Idle || stage == UsbStage::Verify)
                beginUsb(monitor, now, healthy() && device);
        }

        if (stage == UsbStage::Idle || stage == UsbStage::Verify) {
            poll();
            const bool ftdiError = device && ftdi.faulted();
            const bool usbError = !ready || ftdiError || monitor.usbFault();
            if (usbError) {
                noteUsbFault(now, !ready ? UsbHost : ftdiError ? Ftdi : Transport);
                if (stage == UsbStage::Idle || !remaining(now, due))
                    beginUsb(monitor, now, healthy() && device && stage == UsbStage::Idle);
            } else if (healthy() && ftdi.ready()) {
                stage = UsbStage::Idle;
                if (!verifyingUsb) {
                    verifyingUsb = true;
                    usbHealthySince = now;
                }
                if (uint32_t(now - usbHealthySince) >= 4000) {
                    usbAttempts = 0;
                    persistent = false;
                }
            } else if (stage == UsbStage::Idle) {
                stage = UsbStage::Verify;
                due = now + 5000;
            } else if (!remaining(now, due)) {
                if (device) noteUsbFault(now, UsbHost);
                beginUsb(monitor, now, false);
            }
        } else {
            const bool restartHost = stage == UsbStage::Host;
            const auto result = recover(restartHost);
            if (result == RecoveryResult::Complete) {
                stage = UsbStage::Verify;
                due = now + 5000;
            } else if ((result == RecoveryResult::Failed || !remaining(now, due)) && !restartHost) {
                stage = UsbStage::Host;
                due = now + 4000;
            } else if (restartHost && !remaining(now, due)) {
                noteUsbFault(now, UsbHost);
                due = now + 4000;
            }
        }

        if (persistent && !transportReady() && resets() < Ms42Wifi::restartLimit &&
            !remaining(now, restartDue)) {
            monitor.interruptTransport();
            Ms42Wifi::settle(monitor);
            Ms42Wifi::Recorder::flush(250);
            if (save(usbFaultReason, resets() + 1)) esp_restart();
            restartDue = now + Ms42Wifi::restartDelay(resets());
        }
    }

    bool transportReady() const {
        return !restartRequested && stage == UsbStage::Idle &&
            UsbHostRuntime::healthy() && UsbHostRuntime::ftdi.ready();
    }

    void acquire(Ms42::Monitor& monitor, uint32_t now) {
        if (Ms42Wifi::Ota::updating()) return;
        if (!transportReady()) {
            trackingStable = false;
            phase = restartRequested ? "restarting" : stage == UsbStage::Ftdi ? "ftdi" :
                stage == UsbStage::Host ? "usb_host" : "enumerating";
            attempt = usbAttempts;
            wait = stage == UsbStage::Verify ? remaining(now, due) : 0;
            if (persistent && resets() >= Ms42Wifi::restartLimit) phase = "exhausted";
            return;
        }
        if (!monitor.fresh(now)) trackingStable = false;
        if (monitor.samples() != observedSamples) {
            observedSamples = monitor.samples();
            ecuAttempts = 0;
            ecuRetry = false;
            if (!trackingStable) { stableSince = now; trackingStable = true; }
            if (resets() && uint32_t(now - stableSince) >= Ms42Wifi::stableAcquisitionMs)
                save(savedReason(), 0);
        }

        phase = monitor.fresh(now) ? "acquiring" : enabled ? "waiting_ecu" : "paused";
        attempt = ecuAttempts;
        wait = 0;
        if (!enabled || monitor.running() || monitor.waiting() || monitor.usbFault()) return;
        if (monitor.locked()) {
            if (!ecuRetry) {
                due = now + Ms42Wifi::ecuRetryDelay(ecuAttempts);
                ecuRetry = true;
            }
            phase = "ecu_retry";
            attempt = unsigned(ecuAttempts) + 1;
            wait = remaining(now, due);
            if (wait) return;
        }
        if (!Ms42Wifi::Recorder::canStart()) return;
        if (ecuRetry) monitor.retryEcu();
        if (Ms42Wifi::command(monitor, Ms42::Command::Live, now) && ecuRetry) {
            ecuRetry = false;
            if (ecuAttempts < 255) ++ecuAttempts;
        }
    }

    Ms42Wifi::RecoveryStatus status() const {
        const uint32_t restartWait = persistent && !transportReady() && resets() < Ms42Wifi::restartLimit
            ? remaining(millis(), restartDue) : 0;
        return {phase, attempt, wait, faultRecord, restartWait};
    }
};
} // namespace Ms42App
