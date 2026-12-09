const protocols = ["ELRS", "Crossfire", "FrSky"];
const profiles = ["Profile 1", "Profile 2", "Profile 3"];
const functions = ["Arm", "Reset", "Turtle Mode", "Beeper", "Flight Mode", "Camera",
  "Function 7", "Function 8", "Function 9", "Function 10", "Function 11", "Function 12"];
const timeouts = ["Never", "15 sec", "30 sec", "1 min", "3 min", "5 min", "10 min"];
const autoReturns = ["OFF", "5 sec", "10 sec", "15 sec", "30 sec"];
const frskyModes = ["Internal", "CH16 Signal"];
const monitors = ["home", "sticks", "channels", "receiver"];
const cycle = (value, offset, length) => (value + offset + length) % length;
const rows = values => values.map(value => [value, ""]);

export class ProDemo {
  constructor() {
    this.reset();
  }

  reset() {
    this.page = "home";
    this.protocol = 0;
    this.profile = 0;
    this.auto = false;
    this.linked = true;
    this.settings = { brightness: 70, timeout: 2, autoReturn: 2, frsky: 0 };
    this.mappings = new Map();
    this.cursors = {};
    this.demoChannel = 7;
    this.detected = null;
    this.inputOn = false;
    this.notice = "";
    this.after = null;
  }

  get rx() { return protocols[this.protocol]; }
  get profileName() { return profiles[this.profile]; }
  get scanning() { return this.auto && !this.linked; }
  get cursor() { return this.cursors[this.page] ?? 0; }
  set cursor(value) { this.cursors[this.page] = value; }

  mapping(protocol = this.protocol) {
    const key = this.profile + ":" + protocol;
    if (!this.mappings.has(key)) {
      this.mappings.set(key, functions.map((_, index) => index + 5));
    }
    return this.mappings.get(key);
  }

  open(page, cursor) {
    this.page = page;
    if (cursor !== undefined) this.cursor = cursor;
  }

  notify(title, detail, next) {
    this.notice = detail;
    this.open("notice");
    this.after = { title, next, delay: 1050 };
  }

  finishTransition() {
    const next = this.after?.next;
    this.after = null;
    if (next) this.open(next);
    if (next === "bindDone") this.after = { next: "home", delay: 1500 };
  }

  list(action, size, parent) {
    if (action === "hold" && parent) {
      this.open(parent);
    } else if (action === "back" || action === "next") {
      this.cursor = cycle(this.cursor, action === "back" ? -1 : 1, size);
    }
  }

  tap(action) {
    if (this.page === "notice") return;
    this.notice = "";
    if (monitors.includes(this.page)) {
      const index = monitors.indexOf(this.page);
      if (action === "enter") this.open("menu");
      if (action === "next") this.open(monitors[cycle(index, 1, monitors.length)]);
      if (action === "back" && index > 0) this.open(monitors[index - 1]);
      return;
    }
    switch (this.page) {
      case "menu":
        if (action !== "enter") return this.list(action, 6, "home");
        if (this.auto && this.cursor < 2) {
          this.notice = "Turn off Auto Select in Settings to bind or select the receiver manually.";
          return;
        }
        if (this.cursor === 1) this.open("protocol", this.protocol);
        else this.open(["bindConfirm", "", "switches", "settings", "system", "device"][this.cursor],
          this.cursor === 2 ? 0 : undefined);
        return;
      case "protocol":
        if (action !== "enter") return this.list(action, protocols.length, "menu");
        this.protocol = this.cursor;
        return this.notify("Protocol Saved", this.rx + " selected.", "menu");
      case "bindConfirm":
        if (action === "back") this.open("menu");
        if (action === "enter") {
          this.open("binding", 0);
          this.after = { next: "bindDone", delay: this.protocol === 1 ? 850 : 1700 };
          this.linked = false;
        }
        return;
      case "binding":
      case "bindDone":
        if (action === "back") {
          this.after = null;
          this.open("menu");
        }
        return;
      case "settings":
        if (action !== "enter") return this.list(action, 5, "menu");
        if (this.cursor === 2) {
          this.auto = !this.auto;
          this.notice = "Auto Select " + (this.auto ? "enabled." : "disabled.");
          return;
        }
        this.open(["brightness", "timeout", "", "autoReturn", "frsky"][this.cursor]);
        if (this.page === "frsky") this.cursor = this.settings.frsky;
        return;
      case "brightness":
        if (action === "enter") return this.notify("Brightness Saved", "", "settings");
        if (action === "next" || action === "back") {
          this.settings.brightness = Math.max(0, Math.min(100, this.settings.brightness + (action === "next" ? 5 : -5)));
        }
        return;
      case "timeout":
      case "autoReturn": {
        if (action === "back") return this.open("settings");
        if (action === "next") {
          this.settings[this.page] = cycle(this.settings[this.page], 1,
            this.page === "timeout" ? timeouts.length : autoReturns.length);
        }
        if (action === "enter") return this.notify(this.page === "timeout" ? "Timeout Saved" : "Auto Return Saved", "", "settings");
        return;
      }
      case "frsky":
        if (action === "hold") return this.open("settings");
        if (action === "back" || action === "next") this.cursor = 1 - this.cursor;
        if (action === "enter") {
          this.settings.frsky = this.cursor;
          return this.notify("FrSky Mode Saved", "", "settings");
        }
        return;
      case "device":
        if (action === "back") this.open("menu");
        return;
      case "system":
        if (action !== "enter") return this.list(action, 2, "menu");
        if (this.cursor === 1) {
          this.reset();
          return this.notify("Factory Reset", "Demo settings cleared.", "home");
        }
        return this.notify("Rebooting", "", "home");
      case "switches":
        if (action !== "enter") return this.list(action, 5, "menu");
        if (this.cursor === 0 && !this.linked) {
          this.notice = "Connect the demo radio before starting the wizard.";
          return;
        }
        this.detected = null;
        this.viewProtocol = this.protocol;
        this.open(["wizard", "mapping", "edit", "test", "profile"][this.cursor],
          this.cursor === 4 ? this.profile : 0);
        return;
      case "mapping":
        if (action === "enter" && this.scanning) this.viewProtocol = cycle(this.viewProtocol, 1, protocols.length);
        else this.list(action, 2, "switches");
        return;
      case "test":
        if (action === "enter") this.open("switches");
        else this.list(action, functions.length, "switches");
        return;
      case "profile":
        if (action !== "enter") return this.list(action, profiles.length, "switches");
        this.profile = this.cursor;
        return this.notify("Profile Selected", this.profileName, "switches");
      case "edit":
        if (action !== "enter") return this.list(action, functions.length, "switches");
        if (!this.linked) {
          this.notice = "Connect the demo radio before editing.";
          return;
        }
        this.detected = null;
        this.open("detect", this.cursor);
        return;
      case "detect":
        if (action === "hold") this.open("switches");
        if (action === "back") {
          if (this.detected === null) this.open("edit");
          else this.detected = null;
        }
        if (action === "next") {
          this.mapping()[this.cursor] = null;
          return this.notify("Disabled", "USB button now inactive.", "edit");
        }
        if (action === "enter" && this.storeDetected()) {
          return this.notify("Mapping Updated", "", "edit");
        }
        return;
      case "wizard":
        if (action === "next") {
          return this.notify("Wizard Exit", "Completed items saved. Current item unchanged.", "switches");
        }
        if (action === "back") {
          if (this.detected !== null) {
            this.detected = null;
            return;
          }
          this.mapping()[this.cursor] = null;
          return this.advanceWizard();
        }
        if (action === "enter" && this.storeDetected()) this.advanceWizard();
        return;
      default:
        return;
    }
  }

  storeDetected() {
    if (this.detected === null) {
      this.notice = "Move a demo radio switch first.";
      return false;
    }
    const map = this.mapping();
    const oldIndex = map.indexOf(this.detected);
    if (oldIndex !== -1) map[oldIndex] = map[this.cursor];
    map[this.cursor] = this.detected;
    return true;
  }

  advanceWizard() {
    this.detected = null;
    if (this.cursor === functions.length - 1) {
      this.notify("Wizard Saved", this.profileName + " · " + this.rx, "switches");
    } else {
      this.cursor++;
    }
  }

  moveSwitch(channel) {
    this.demoChannel = channel;
    this.inputOn = !this.inputOn;
    if (this.linked && (this.page === "wizard" || this.page === "detect")) {
      this.detected = channel;
      this.notice = "";
    }
  }

  screen() {
    const list = (title, items, selected, footer = ["BACK", "ENTER", "NEXT"]) =>
      ({ title, items, selected, footer });
    const message = (title, lines, footer = ["", "", ""]) => ({ title, lines, footer });
    const currentMap = () => this.mapping().map((channel, index) =>
      [functions[index], channel === null ? "SKIP" : "CH" + channel]);
    switch (this.page) {
      case "home":
        if (this.scanning) return { image: "auto-search", title: "Home · Auto Search" };
        if (!this.linked && this.protocol === 0) return { image: "home-offline", title: "Home · Disconnected" };
        if (this.protocol === 0) return { image: "home", title: "Home · ELRS" };
        return message("LINK STATUS", [this.linked ? "CONNECTED" : "DISCONNECTED", this.rx, "NEXT: Stick Monitor"], ["", "MENU", ""]);
      case "sticks":
        return this.linked ? { image: "sticks", title: "Stick Monitor" } :
          message("Stick Monitor", ["Receiver Offline", "THR/YAW                       ROLL/PIT"], ["HOME", "MENU", ""]);
      case "channels":
        if (this.scanning) return { image: "channels-search", title: "Channel Monitor · Auto Search" };
        return this.linked ? { image: "channels", title: "Channel Monitor" } :
          message("Channel Monitor", ["Receiver Offline"], ["STICK", "MENU", "HOME"]);
      case "receiver":
        return list("Receiver Info", [
          ["Protocol", this.rx], ["Signal", (this.protocol === 2 ? "SBUS" : "CRSF") + (this.linked ? " OK" : " Wait")],
          ["Receiver", this.linked ? "Online" : "Offline"],
          [this.protocol === 0 ? "LQ" : "Link", this.linked ? (this.protocol === 0 ? "98%" : "Connected") : "--"],
          ["Packets", this.linked ? "12420" : "0"], ["USB HID", "Connected"], ["Firmware", "2.2.3"],
        ], -1, ["CH", "MENU", "HOME"]);
      case "menu": {
        const items = [this.auto ? "Bind Disabled" : "Bind " + this.rx, "RX Protocol",
          "Switch Mapping", "Settings", "System", "Device Info"];
        const start = Math.max(0, this.cursor - 4);
        return list("Main Menu", rows(items.slice(start, start + 5)), this.cursor - start);
      }
      case "protocol":
        return list("RX Protocol", rows(protocols), this.cursor, ["BACK", "SAVE", "NEXT"]);
      case "bindConfirm":
        return message("Bind", [this.rx, "Receiver?"], ["NO", "YES", ""]);
      case "binding":
        return { image: ["bind-elrs", "bind-crossfire", "bind-frsky"][this.protocol], title: this.rx + " Bind" };
      case "bindDone":
        return message(this.rx + " Bind", ["Bind sequence done", "Returning Home…"], ["MENU", "", ""]);
      case "settings":
        return list("Settings", [["Brightness", ""], ["Timeout", ""], ["Auto Select", this.auto ? "ON" : "OFF"],
          ["Auto Return", ""], ["FrSky Link", ""]], this.cursor);
      case "brightness":
        return { ...message("Brightness", ["Adjust screen backlight", this.settings.brightness + "%"], ["LOW", "SAVE", "HIGH"]),
          meter: this.settings.brightness };
      case "timeout":
        return message("Screen Timeout", ["Auto sleep after inactivity", timeouts[this.settings.timeout]], ["BACK", "SAVE", "NEXT"]);
      case "autoReturn":
        return message("Auto Return", ["Return Home after inactivity", autoReturns[this.settings.autoReturn]], ["BACK", "SAVE", "NEXT"]);
      case "frsky":
        return list("FrSky Link", rows(frskyModes), this.cursor, ["BACK", "SAVE", "NEXT"]);
      case "device":
        return list("Device Info", [["Device", "AK SimLink Pro"], ["Firmware", "2.2.3"],
          ["Hardware", "ESP32-S3 N16R8"], ["Display", "240x240 IPS"], ["USB Mode", "HID Gamepad"], ["Receiver", this.rx]], -1, ["BACK", "", ""]);
      case "system":
        return list("System", rows(["Reboot", "Factory Reset"]), this.cursor);
      case "switches":
        return list("Switch Mapping", rows(["Channel Wizard", "View Mapping", "Edit One Switch", "Switch Test", "Select Profile"]), this.cursor);
      case "mapping":
        return list("Mapping · " + protocols[this.viewProtocol], this.mapping(this.viewProtocol)
          .slice(this.cursor * 6, this.cursor * 6 + 6).map((channel, i) =>
            [functions[this.cursor * 6 + i], channel === null ? "SKIP" : "CH" + channel]),
          -1, ["BACK", this.scanning ? "CHANGE RX" : "CONNECTED", "NEXT"]);
      case "test":
      case "edit": {
        if (this.page === "test" && this.scanning) return { image: "switch-search", title: "Switch Test · Auto Search" };
        const testing = this.page === "test";
        const items = currentMap();
        if (testing) {
          for (const row of items) {
            row[1] += row[1] === "CH" + this.demoChannel && this.linked && this.inputOn ? " ON" : " OFF";
          }
        }
        const start = Math.max(0, this.cursor - 4);
        return list(testing ? "Switch Test" : "Edit Switch", items.slice(start, start + 5), this.cursor - start,
          ["BACK", testing ? "ENTER" : "EDIT", "NEXT"]);
      }
      case "profile":
        return list("Profile", profiles.map((profile, i) => [profile, i === this.profile ? "ACTIVE" : ""]), this.cursor, ["BACK", "SAVE", "NEXT"]);
      case "wizard":
      case "detect": {
        const wizard = this.page === "wizard";
        const found = this.detected !== null;
        return message(wizard ? "Set " + functions[this.cursor] : "Editing " + functions[this.cursor],
          [this.profileName + " · " + this.rx, found ? "Detected: CH" + this.detected : "Waiting for movement",
            wizard ? "Item " + (this.cursor + 1) + "/12" : "Move desired radio switch"],
          [found ? "RETRY" : (wizard ? "SKIP" : "CANCEL"), wizard ? "CONFIRM" : "SAVE", wizard ? "EXIT" : "SKIP"]);
      }
      case "notice":
        return message(this.after.title, [this.notice]);
    }
  }
}

const template = `
  <style>
    :host { display:block; color:#f5f7fa; font: 1rem/1.5 system-ui,sans-serif; }
    * { box-sizing:border-box; }
    .demo { display:grid; grid-template-columns:minmax(0,21rem) minmax(0,1fr); align-items:center; gap:clamp(1rem,4vw,2.5rem); padding:clamp(.85rem,3vw,1.6rem); background:#111923; border:1px solid #374758; border-radius:1rem; }
    .device { width:min(100%,21rem); margin:auto; padding:clamp(.65rem,2vw,1rem); border:1px solid #566475; background:#212b36; border-radius:1.1rem; box-shadow:0 6px 0 #070a0e; }
    .screen { aspect-ratio:1; position:relative; overflow:hidden; border-radius:.3rem; background:#000; display:grid; grid-template-rows:auto 1fr auto; font-family:ui-monospace,monospace; container-type:inline-size; }
    .screen img { display:block; position:absolute; inset:0; width:100%; height:100%; }
    .top,.footer { display:flex; align-items:center; justify-content:space-between; padding:.25em .45em; line-height:1.35; min-height:9cqw; font-size:4.2cqw; }
    .top { background:#202428; }
    .version { margin-left:auto; }
    .dot { width:.75em; height:.75em; border-radius:50%; margin-left:.55em; background:#53ed58; }
    .dot.offline { background:#ff5549; }
    .body { padding:4.5cqw 5cqw 1cqw; min-height:0; }
    .body h3 { font:700 7cqw/1.16 ui-monospace,monospace; margin:0 0 4cqw; color:#f5f7fa; }
    .body p { font-size:4.5cqw; margin:0 0 3cqw; color:#e2f3ff; }
    .items { display:grid; gap:1cqw; list-style:none; padding:0; margin:0; }
    .items li { display:flex; justify-content:space-between; gap:.25em; font-size:4.4cqw; line-height:1.4; padding:.14em .3em; border-radius:3px; margin:0; }
    .items .current { background:#ffe000; color:#171100; font-weight:700; }
    .items li:not(.current) .value { color:#40f7ff; }
    .footer { border-top:1px solid #2d3237; display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); text-align:center; font-size:3.9cqw; }
    progress { width:100%; accent-color:#ffe000; height:.55rem; }
    .buttons { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:.4rem; margin-top:.65rem; }
    button, select { font:inherit; color:inherit; border:1px solid #5d6d81; background:#202a38; border-radius:.55rem; }
    button { cursor:pointer; padding:.45rem .65rem; }
    button:hover { border-color:#ffe000; }
    button:focus-visible,select:focus-visible,a:focus-visible { outline:2px solid #ffe000; outline-offset:3px; }
    .buttons button { min-height:3.25rem; padding:.35rem .15rem; color:#f5f7fa; font-size:.9rem; font-weight:700; touch-action:manipulation; user-select:none; }
    .buttons button:nth-child(2) { color:#181100; background:#ffe000; border-color:#ffe000; }
    .help p { margin:0 0 .75rem; font-size:.92rem; color:#ced8e5; }
    .help strong { color:#fff; }
    .extras,.radio { display:flex; flex-wrap:wrap; align-items:center; gap:.45rem; margin-block:.6rem; }
    .extras button,.radio button,.radio label,.radio select { font-size:.85rem; }
    .radio select { padding:.32rem; }
    .notice { min-height:1.4em; margin-top:.8rem; color:#ffdf59; }
    a { color:#ffe000; text-underline-offset:.22em; }
    [hidden] { display:none !important; }
    @media(max-width:42rem) { .demo { grid-template-columns:1fr; } }
  </style>
  <div class="demo">
    <div class="device">
      <div class="screen" role="region" aria-label="SimLink Pro display"></div>
      <div class="buttons" aria-label="Device buttons">
        <button type="button" data-action="back">Back</button>
        <button type="button" data-action="enter">Enter</button>
        <button type="button" data-action="next">Next</button>
      </div>
    </div>
    <div class="help">
      <p><strong>Try the controls.</strong> Press <strong>Enter</strong> for the Main Menu or <strong>Next</strong> to cycle through the monitors. Follow the labels at the bottom of the screen.</p>
      <p>Press and hold <strong>Back</strong> for half a second, or use <strong>Hold Back</strong>, to leave menus where a tap moves to the previous item.</p>
      <div class="extras">
        <button type="button" data-action="hold">Hold Back</button>
        <button type="button" data-action="link">Disconnect demo radio</button>
        <button type="button" data-action="reset">Restart demo</button>
      </div>
      <div class="radio" hidden>
        <label>Demo radio channel <select aria-label="Demo radio channel"></select></label>
        <button type="button" data-action="move">Flip radio switch</button>
      </div>
      <p>Example receiver readings. Display timers are paused in this browser demo.</p>
      <a href="pro-controls.html#navigation">Open the screen navigation tree</a>
      <div class="notice" role="status"></div>
    </div>
  </div>
`;

const assetRoot = new URL("hardware/screens/", import.meta.url);

if (typeof customElements !== "undefined" && !customElements.get("ak-pro-demo")) {
  customElements.define("ak-pro-demo", class extends HTMLElement {
    constructor() {
      super();
      this.model = new ProDemo();
      this.attachShadow({ mode: "open" }).innerHTML = template;
      this.display = this.shadowRoot.querySelector(".screen");
      this.feedback = this.shadowRoot.querySelector(".notice");
      this.radio = this.shadowRoot.querySelector(".radio");
      this.channel = this.radio.querySelector("select");
      for (let channel = 5; channel <= 16; channel++) this.channel.add(new Option("CH" + channel, channel));
      this.channel.value = "7";
      this.linkButton = this.shadowRoot.querySelector('[data-action="link"]');
      const backButton = this.shadowRoot.querySelector('[data-action="back"]');
      let backStart = null;
      backButton.addEventListener("pointerdown", () => { backStart = performance.now(); });
      backButton.addEventListener("pointercancel", () => { backStart = null; });
      this.shadowRoot.addEventListener("click", event => {
        const action = event.target.closest("button")?.dataset.action;
        if (!action) return;
        const held = action === "back" && event.detail > 0 &&
          backStart !== null && performance.now() - backStart >= 500;
        backStart = null;
        this.dispatchButton(held ? "hold" : action);
      });
      this.shadowRoot.addEventListener("keydown", event => {
        if (event.target.matches("select")) return;
        const action = { ArrowLeft: "back", ArrowRight: "next", ArrowDown: "next", ArrowUp: "back" }[event.key];
        if (action) {
          event.preventDefault();
          this.dispatchButton(action);
        }
      });
    }

    connectedCallback() { this.render(); }
    disconnectedCallback() { clearTimeout(this.timer); }

    dispatchButton(action) {
      if (action === "reset") {
        this.model.reset();
        this.channel.value = "7";
      } else if (action === "link") {
        this.model.linked = !this.model.linked;
        if (!this.model.linked) this.model.detected = null;
      } else if (action === "move") {
        this.model.moveSwitch(Number(this.channel.value));
      } else {
        this.model.tap(action);
      }
      this.render();
    }

    render() {
      const screen = this.model.screen();
      this.display.replaceChildren();
      if (screen.image) {
        const img = document.createElement("img");
        img.src = new URL(screen.image + ".svg", assetRoot);
        img.alt = screen.title;
        this.display.append(img);
      } else {
        this.display.innerHTML = '<div class="top">AK SimLink<span class="version">FW2.2.3</span><span class="dot"></span></div><div class="body"></div><div class="footer"></div>';
        this.display.querySelector(".dot").classList.toggle("offline", !this.model.linked);
        const body = this.display.querySelector(".body");
        const addText = (parent, tag, text, className) => {
          const element = document.createElement(tag);
          element.textContent = text;
          if (className) element.className = className;
          parent.append(element);
          return element;
        };
        addText(body, "h3", screen.title);
        if (screen.items) {
          const list = addText(body, "ul", "", "items");
          for (const [index, [label, value]] of screen.items.entries()) {
            const row = addText(list, "li", "", screen.selected === index ? "current" : "");
            if (screen.selected === index) row.setAttribute("aria-current", "true");
            addText(row, "span", (screen.selected === index ? "› " : "") + label);
            if (value) addText(row, "span", value, "value");
          }
        }
        for (const line of screen.lines ?? []) if (line) addText(body, "p", line);
        if (screen.meter !== undefined) {
          const meter = addText(body, "progress", screen.meter + "%");
          meter.max = 100;
          meter.value = screen.meter;
          meter.setAttribute("aria-label", "Brightness");
        }
        const footer = this.display.querySelector(".footer");
        for (const label of screen.footer) addText(footer, "span", label);
      }
      this.linkButton.textContent = this.model.linked ? "Disconnect demo radio" : "Connect demo radio";
      this.radio.hidden = !["wizard", "detect", "test"].includes(this.model.page);
      this.radio.querySelector("button").disabled = !this.model.linked;
      const current = screen.items?.[screen.selected];
      this.feedback.textContent = this.model.notice || screen.title + (current ? " · " + current[0] : "");
      if (this.scheduled !== this.model.after || (this.model.after && !this.timer)) {
        clearTimeout(this.timer);
        this.scheduled = this.model.after;
        this.timer = this.scheduled ? setTimeout(() => {
          this.timer = null;
          this.model.finishTransition();
          this.render();
        }, this.scheduled.delay) : null;
      }
    }
  });
}
