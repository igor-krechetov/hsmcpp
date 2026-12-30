#!/usr/bin/env python3
"""Measure the marginal flash / RAM / heap cost of hsmcpp states and transitions on ESP8266.

For every element kind, builds the 01_blink example with N extra elements (N = 0, 10, 20),
flashes it to the board, and reads over serial the heap used by HSM construction and
initialize(). Results are printed and written to bench_results.json in the work directory.

Usage:
    python3 bench_elements.py --port /dev/ttyUSB0 [--pio pio] [--workdir ./bench_project]

See ../footprint_esp8266.md for the results and method.
"""
import json
import os
import re
import subprocess
import sys
import time

import argparse

import serial  # pyserial, installed together with PlatformIO

PIO = 'pio'
PROJ = 'bench_project'
PORT = '/dev/ttyUSB0'

BASE_STATES = '''    <state id="LED_On">
        <transition type="external" event="ON_TIMER_SWITCH" target="LED_Off"/>
        <invoke srcexpr="onOn"/>
    </state>
    <state id="LED_Off">
        <transition type="external" event="ON_TIMER_SWITCH" target="LED_On"/>
        <invoke srcexpr="onOff"/>
    </state>
    <state id="setup">
        <transition type="external" event="START" target="LED_On"/>
        <onexit>
            <script>start_timer(SWITCH,1000,false)</script>
        </onexit>
    </state>
'''

# kind -> (scxml for extra elements, extra transitions inside LED_On, C++ overrides)
def variant(kind, n):
    states, led_on_tr, methods = '', '', ''
    for i in range(n):
        if kind == 'state':
            states += f'    <state id="S{i}"/>\n'
        elif kind == 'state_changed_cb':
            states += f'    <state id="S{i}"><invoke srcexpr="onS{i}"/></state>\n'
            methods += f'    void onS{i}(const hsmcpp::VariantVector_t&) override {{ ++gCounter; }}\n'
        elif kind == 'state_enter_exit_cb':
            states += (f'    <state id="S{i}"><onentry><script>onEnterS{i}</script></onentry>'
                       f'<onexit><script>onExitS{i}</script></onexit></state>\n')
            methods += (f'    bool onEnterS{i}(const hsmcpp::VariantVector_t&) override {{ ++gCounter; return true; }}\n'
                        f'    bool onExitS{i}() override {{ ++gCounter; return true; }}\n')
        elif kind == 'substate':
            pass  # handled below
        elif kind == 'transition':
            led_on_tr += f'        <transition type="external" event="E{i}" target="LED_Off"/>\n'
        elif kind == 'transition_cb':
            led_on_tr += (f'        <transition type="external" event="E{i}" target="LED_Off">'
                          f'<script>onT{i}</script></transition>\n')
            methods += f'    void onT{i}(const hsmcpp::VariantVector_t&) override {{ ++gCounter; }}\n'
        elif kind == 'transition_cond':
            led_on_tr += f'        <transition type="external" event="E{i}" cond="checkT{i}" target="LED_Off"/>\n'
            methods += f'    bool checkT{i}(const hsmcpp::VariantVector_t&) override {{ return (++gCounter) > 0; }}\n'
        else:
            raise ValueError(kind)
    if kind == 'substate' and n > 0:
        children = ''.join(f'        <state id="S{i}"/>\n' for i in range(n))
        states = f'    <state id="P" initial="S0">\n{children}    </state>\n'
    base = BASE_STATES.replace('        <invoke srcexpr="onOn"/>\n', led_on_tr + '        <invoke srcexpr="onOn"/>\n', 1)
    scxml = ('<?xml version="1.0" encoding="UTF-8"?>\n'
             '<scxml xmlns="http://www.w3.org/2005/07/scxml" version="1.0" binding="early" '
             'name="blink.scxml" initial="setup">\n' + base + states + '</scxml>\n')
    return scxml, methods


MAIN = r'''#include <Arduino.h>
#include <hsmcpp.hpp>
#include <memory>
#include "BlinkHsmBase.hpp"

volatile uint32_t gCounter = 0;

class BlinkHSM : public BlinkHsmBase {
protected:
    void onOff(const hsmcpp::VariantVector_t&) override { digitalWrite(LED_BUILTIN, LOW); }
    void onOn(const hsmcpp::VariantVector_t&) override { digitalWrite(LED_BUILTIN, HIGH); }
@METHODS@};

BlinkHSM* gHSM = nullptr;
std::shared_ptr<hsmcpp::HsmEventDispatcherArduino> gDispatcher;

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200);
    delay(200);
    const uint32_t heapBefore = ESP.getFreeHeap();
    gHSM = new BlinkHSM();
    gDispatcher = hsmcpp::HsmEventDispatcherArduino::create();
    gHSM->initialize(gDispatcher);
    const uint32_t heapAfter = ESP.getFreeHeap();
    gHSM->transition(BlinkHsmEvents::START);
    gDispatcher->dispatchEvents();
    Serial.printf("\nHSMCPP_HEAP init=%u running=%u\n", heapBefore - heapAfter, heapBefore - ESP.getFreeHeap());
}

void loop() { gDispatcher->dispatchEvents(); }
'''

INI = '''[env:nodemcuv2]
platform = espressif8266
board = nodemcuv2
framework = arduino
lib_deps = igor-krechetov/hsmcpp@@VERSION@
custom_hsm_files=./blink.scxml:BlinkHsm:Base
custom_hsm_gendir=./src/
upload_port = @PORT@
'''


def build_and_flash(scxml, methods):
    with open(os.path.join(PROJ, 'blink.scxml'), 'w') as f:
        f.write(scxml)
    with open(os.path.join(PROJ, 'src', 'main.cpp'), 'w') as f:
        f.write(MAIN.replace('@METHODS@', methods))
    out = subprocess.run([PIO, 'run', '-t', 'upload'], cwd=PROJ, capture_output=True, text=True).stdout
    flash = int(re.search(r'Flash:.*used (\d+) bytes', out).group(1))
    ram = int(re.search(r'RAM:.*used (\d+) bytes', out).group(1))
    if 'SUCCESS' not in out:
        sys.exit(out[-3000:])
    return flash, ram


def read_heap():
    s = serial.Serial(PORT, 115200, timeout=0.5)
    s.dtr = False
    s.rts = True
    time.sleep(0.1)
    s.rts = False
    buf, end = b'', time.time() + 6
    while time.time() < end:
        buf += s.read(512)
        m = re.search(rb'HSMCPP_HEAP init=(\d+) running=(\d+)', buf)
        if m:
            return int(m.group(1)), int(m.group(2))
    return None, None


def main():
    global PIO, PROJ, PORT
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--port', default=PORT, help='serial port of the board')
    parser.add_argument('--pio', default=PIO, help='path to the PlatformIO CLI')
    parser.add_argument('--workdir', default=PROJ, help='scratch PlatformIO project directory')
    parser.add_argument('--version', default='1.2.3', help='hsmcpp version from the PlatformIO registry')
    args = parser.parse_args()
    PIO, PROJ, PORT = args.pio, os.path.abspath(args.workdir), args.port
    if not os.path.isdir(PROJ):
        os.makedirs(os.path.join(PROJ, 'src'))
    with open(os.path.join(PROJ, 'platformio.ini'), 'w') as f:
        f.write(INI.replace('@VERSION@', args.version).replace('@PORT@', PORT))
    kinds = ['state', 'state_changed_cb', 'state_enter_exit_cb', 'substate',
             'transition', 'transition_cb', 'transition_cond']
    results = {}
    runs = [('base', 0)] + [(k, n) for k in kinds for n in (10, 20)]
    for kind, n in runs:
        scxml, methods = variant(kind if kind != 'base' else 'state', n)
        flash, ram = build_and_flash(scxml, methods)
        heap_init, heap_run = read_heap()
        results[f'{kind}:{n}'] = dict(flash=flash, ram=ram, heap_init=heap_init, heap_run=heap_run)
        print(kind, n, results[f'{kind}:{n}'], flush=True)
    with open(os.path.join(PROJ, 'bench_results.json'), 'w') as f:
        json.dump(results, f, indent=2)


if __name__ == '__main__':
    main()
