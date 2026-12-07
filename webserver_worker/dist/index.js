var __defProp = Object.defineProperty;
var __getOwnPropNames = Object.getOwnPropertyNames;
var __defNormalProp = (obj, key, value) => key in obj ? __defProp(obj, key, { enumerable: true, configurable: true, writable: true, value }) : obj[key] = value;
var __name = (target, value) => __defProp(target, "name", { value, configurable: true });
var __esm = (fn, res) => function __init() {
  return fn && (res = (0, fn[__getOwnPropNames(fn)[0]])(fn = 0)), res;
};
var __export = (target, all) => {
  for (var name in all)
    __defProp(target, name, { get: all[name], enumerable: true });
};
var __publicField = (obj, key, value) => {
  __defNormalProp(obj, typeof key !== "symbol" ? key + "" : key, value);
  return value;
};

// node_modules/unenv/dist/runtime/_internal/utils.mjs
function createNotImplementedError(name) {
  return new Error(`[unenv] ${name} is not implemented yet!`);
}
function notImplemented(name) {
  const fn = /* @__PURE__ */ __name(() => {
    throw createNotImplementedError(name);
  }, "fn");
  return Object.assign(fn, { __unenv__: true });
}
function notImplementedClass(name) {
  return class {
    __unenv__ = true;
    constructor() {
      throw new Error(`[unenv] ${name} is not implemented yet!`);
    }
  };
}
var init_utils = __esm({
  "node_modules/unenv/dist/runtime/_internal/utils.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    __name(createNotImplementedError, "createNotImplementedError");
    __name(notImplemented, "notImplemented");
    __name(notImplementedClass, "notImplementedClass");
  }
});

// node_modules/unenv/dist/runtime/node/internal/perf_hooks/performance.mjs
var _timeOrigin, _performanceNow, nodeTiming, PerformanceEntry, PerformanceMark, PerformanceMeasure, PerformanceResourceTiming, PerformanceObserverEntryList, Performance, PerformanceObserver, performance;
var init_performance = __esm({
  "node_modules/unenv/dist/runtime/node/internal/perf_hooks/performance.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_utils();
    _timeOrigin = globalThis.performance?.timeOrigin ?? Date.now();
    _performanceNow = globalThis.performance?.now ? globalThis.performance.now.bind(globalThis.performance) : () => Date.now() - _timeOrigin;
    nodeTiming = {
      name: "node",
      entryType: "node",
      startTime: 0,
      duration: 0,
      nodeStart: 0,
      v8Start: 0,
      bootstrapComplete: 0,
      environment: 0,
      loopStart: 0,
      loopExit: 0,
      idleTime: 0,
      uvMetricsInfo: {
        loopCount: 0,
        events: 0,
        eventsWaiting: 0
      },
      detail: void 0,
      toJSON() {
        return this;
      }
    };
    PerformanceEntry = class {
      __unenv__ = true;
      detail;
      entryType = "event";
      name;
      startTime;
      constructor(name, options) {
        this.name = name;
        this.startTime = options?.startTime || _performanceNow();
        this.detail = options?.detail;
      }
      get duration() {
        return _performanceNow() - this.startTime;
      }
      toJSON() {
        return {
          name: this.name,
          entryType: this.entryType,
          startTime: this.startTime,
          duration: this.duration,
          detail: this.detail
        };
      }
    };
    __name(PerformanceEntry, "PerformanceEntry");
    PerformanceMark = /* @__PURE__ */ __name(class PerformanceMark2 extends PerformanceEntry {
      entryType = "mark";
      constructor() {
        super(...arguments);
      }
      get duration() {
        return 0;
      }
    }, "PerformanceMark");
    PerformanceMeasure = class extends PerformanceEntry {
      entryType = "measure";
    };
    __name(PerformanceMeasure, "PerformanceMeasure");
    PerformanceResourceTiming = class extends PerformanceEntry {
      entryType = "resource";
      serverTiming = [];
      connectEnd = 0;
      connectStart = 0;
      decodedBodySize = 0;
      domainLookupEnd = 0;
      domainLookupStart = 0;
      encodedBodySize = 0;
      fetchStart = 0;
      initiatorType = "";
      name = "";
      nextHopProtocol = "";
      redirectEnd = 0;
      redirectStart = 0;
      requestStart = 0;
      responseEnd = 0;
      responseStart = 0;
      secureConnectionStart = 0;
      startTime = 0;
      transferSize = 0;
      workerStart = 0;
      responseStatus = 0;
    };
    __name(PerformanceResourceTiming, "PerformanceResourceTiming");
    PerformanceObserverEntryList = class {
      __unenv__ = true;
      getEntries() {
        return [];
      }
      getEntriesByName(_name, _type) {
        return [];
      }
      getEntriesByType(type) {
        return [];
      }
    };
    __name(PerformanceObserverEntryList, "PerformanceObserverEntryList");
    Performance = class {
      __unenv__ = true;
      timeOrigin = _timeOrigin;
      eventCounts = /* @__PURE__ */ new Map();
      _entries = [];
      _resourceTimingBufferSize = 0;
      navigation = void 0;
      timing = void 0;
      timerify(_fn, _options) {
        throw createNotImplementedError("Performance.timerify");
      }
      get nodeTiming() {
        return nodeTiming;
      }
      eventLoopUtilization() {
        return {};
      }
      markResourceTiming() {
        return new PerformanceResourceTiming("");
      }
      onresourcetimingbufferfull = null;
      now() {
        if (this.timeOrigin === _timeOrigin) {
          return _performanceNow();
        }
        return Date.now() - this.timeOrigin;
      }
      clearMarks(markName) {
        this._entries = markName ? this._entries.filter((e) => e.name !== markName) : this._entries.filter((e) => e.entryType !== "mark");
      }
      clearMeasures(measureName) {
        this._entries = measureName ? this._entries.filter((e) => e.name !== measureName) : this._entries.filter((e) => e.entryType !== "measure");
      }
      clearResourceTimings() {
        this._entries = this._entries.filter((e) => e.entryType !== "resource" || e.entryType !== "navigation");
      }
      getEntries() {
        return this._entries;
      }
      getEntriesByName(name, type) {
        return this._entries.filter((e) => e.name === name && (!type || e.entryType === type));
      }
      getEntriesByType(type) {
        return this._entries.filter((e) => e.entryType === type);
      }
      mark(name, options) {
        const entry = new PerformanceMark(name, options);
        this._entries.push(entry);
        return entry;
      }
      measure(measureName, startOrMeasureOptions, endMark) {
        let start;
        let end;
        if (typeof startOrMeasureOptions === "string") {
          start = this.getEntriesByName(startOrMeasureOptions, "mark")[0]?.startTime;
          end = this.getEntriesByName(endMark, "mark")[0]?.startTime;
        } else {
          start = Number.parseFloat(startOrMeasureOptions?.start) || this.now();
          end = Number.parseFloat(startOrMeasureOptions?.end) || this.now();
        }
        const entry = new PerformanceMeasure(measureName, {
          startTime: start,
          detail: {
            start,
            end
          }
        });
        this._entries.push(entry);
        return entry;
      }
      setResourceTimingBufferSize(maxSize) {
        this._resourceTimingBufferSize = maxSize;
      }
      addEventListener(type, listener, options) {
        throw createNotImplementedError("Performance.addEventListener");
      }
      removeEventListener(type, listener, options) {
        throw createNotImplementedError("Performance.removeEventListener");
      }
      dispatchEvent(event) {
        throw createNotImplementedError("Performance.dispatchEvent");
      }
      toJSON() {
        return this;
      }
    };
    __name(Performance, "Performance");
    PerformanceObserver = class {
      __unenv__ = true;
      _callback = null;
      constructor(callback) {
        this._callback = callback;
      }
      takeRecords() {
        return [];
      }
      disconnect() {
        throw createNotImplementedError("PerformanceObserver.disconnect");
      }
      observe(options) {
        throw createNotImplementedError("PerformanceObserver.observe");
      }
      bind(fn) {
        return fn;
      }
      runInAsyncScope(fn, thisArg, ...args) {
        return fn.call(thisArg, ...args);
      }
      asyncId() {
        return 0;
      }
      triggerAsyncId() {
        return 0;
      }
      emitDestroy() {
        return this;
      }
    };
    __name(PerformanceObserver, "PerformanceObserver");
    __publicField(PerformanceObserver, "supportedEntryTypes", []);
    performance = globalThis.performance && "addEventListener" in globalThis.performance ? globalThis.performance : new Performance();
  }
});

// node_modules/unenv/dist/runtime/node/perf_hooks.mjs
var init_perf_hooks = __esm({
  "node_modules/unenv/dist/runtime/node/perf_hooks.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_performance();
  }
});

// node_modules/@cloudflare/unenv-preset/dist/runtime/polyfill/performance.mjs
var init_performance2 = __esm({
  "node_modules/@cloudflare/unenv-preset/dist/runtime/polyfill/performance.mjs"() {
    init_perf_hooks();
    globalThis.performance = performance;
    globalThis.Performance = Performance;
    globalThis.PerformanceEntry = PerformanceEntry;
    globalThis.PerformanceMark = PerformanceMark;
    globalThis.PerformanceMeasure = PerformanceMeasure;
    globalThis.PerformanceObserver = PerformanceObserver;
    globalThis.PerformanceObserverEntryList = PerformanceObserverEntryList;
    globalThis.PerformanceResourceTiming = PerformanceResourceTiming;
  }
});

// node_modules/unenv/dist/runtime/mock/noop.mjs
var noop_default;
var init_noop = __esm({
  "node_modules/unenv/dist/runtime/mock/noop.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    noop_default = Object.assign(() => {
    }, { __unenv__: true });
  }
});

// node_modules/unenv/dist/runtime/node/console.mjs
import { Writable } from "node:stream";
var _console, _ignoreErrors, _stderr, _stdout, log, info, trace, debug, table, error, warn, createTask, clear, count, countReset, dir, dirxml, group, groupEnd, groupCollapsed, profile, profileEnd, time, timeEnd, timeLog, timeStamp, Console, _times, _stdoutErrorHandler, _stderrErrorHandler;
var init_console = __esm({
  "node_modules/unenv/dist/runtime/node/console.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_noop();
    init_utils();
    _console = globalThis.console;
    _ignoreErrors = true;
    _stderr = new Writable();
    _stdout = new Writable();
    log = _console?.log ?? noop_default;
    info = _console?.info ?? log;
    trace = _console?.trace ?? info;
    debug = _console?.debug ?? log;
    table = _console?.table ?? log;
    error = _console?.error ?? log;
    warn = _console?.warn ?? error;
    createTask = _console?.createTask ?? /* @__PURE__ */ notImplemented("console.createTask");
    clear = _console?.clear ?? noop_default;
    count = _console?.count ?? noop_default;
    countReset = _console?.countReset ?? noop_default;
    dir = _console?.dir ?? noop_default;
    dirxml = _console?.dirxml ?? noop_default;
    group = _console?.group ?? noop_default;
    groupEnd = _console?.groupEnd ?? noop_default;
    groupCollapsed = _console?.groupCollapsed ?? noop_default;
    profile = _console?.profile ?? noop_default;
    profileEnd = _console?.profileEnd ?? noop_default;
    time = _console?.time ?? noop_default;
    timeEnd = _console?.timeEnd ?? noop_default;
    timeLog = _console?.timeLog ?? noop_default;
    timeStamp = _console?.timeStamp ?? noop_default;
    Console = _console?.Console ?? /* @__PURE__ */ notImplementedClass("console.Console");
    _times = /* @__PURE__ */ new Map();
    _stdoutErrorHandler = noop_default;
    _stderrErrorHandler = noop_default;
  }
});

// node_modules/@cloudflare/unenv-preset/dist/runtime/node/console.mjs
var workerdConsole, assert, clear2, context, count2, countReset2, createTask2, debug2, dir2, dirxml2, error2, group2, groupCollapsed2, groupEnd2, info2, log2, profile2, profileEnd2, table2, time2, timeEnd2, timeLog2, timeStamp2, trace2, warn2, console_default;
var init_console2 = __esm({
  "node_modules/@cloudflare/unenv-preset/dist/runtime/node/console.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_console();
    workerdConsole = globalThis["console"];
    ({
      assert,
      clear: clear2,
      context: (
        // @ts-expect-error undocumented public API
        context
      ),
      count: count2,
      countReset: countReset2,
      createTask: (
        // @ts-expect-error undocumented public API
        createTask2
      ),
      debug: debug2,
      dir: dir2,
      dirxml: dirxml2,
      error: error2,
      group: group2,
      groupCollapsed: groupCollapsed2,
      groupEnd: groupEnd2,
      info: info2,
      log: log2,
      profile: profile2,
      profileEnd: profileEnd2,
      table: table2,
      time: time2,
      timeEnd: timeEnd2,
      timeLog: timeLog2,
      timeStamp: timeStamp2,
      trace: trace2,
      warn: warn2
    } = workerdConsole);
    Object.assign(workerdConsole, {
      Console,
      _ignoreErrors,
      _stderr,
      _stderrErrorHandler,
      _stdout,
      _stdoutErrorHandler,
      _times
    });
    console_default = workerdConsole;
  }
});

// node_modules/wrangler/_virtual_unenv_global_polyfill-@cloudflare-unenv-preset-node-console
var init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console = __esm({
  "node_modules/wrangler/_virtual_unenv_global_polyfill-@cloudflare-unenv-preset-node-console"() {
    init_console2();
    globalThis.console = console_default;
  }
});

// node_modules/unenv/dist/runtime/node/internal/process/hrtime.mjs
var hrtime;
var init_hrtime = __esm({
  "node_modules/unenv/dist/runtime/node/internal/process/hrtime.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    hrtime = /* @__PURE__ */ Object.assign(/* @__PURE__ */ __name(function hrtime2(startTime) {
      const now = Date.now();
      const seconds = Math.trunc(now / 1e3);
      const nanos = now % 1e3 * 1e6;
      if (startTime) {
        let diffSeconds = seconds - startTime[0];
        let diffNanos = nanos - startTime[0];
        if (diffNanos < 0) {
          diffSeconds = diffSeconds - 1;
          diffNanos = 1e9 + diffNanos;
        }
        return [diffSeconds, diffNanos];
      }
      return [seconds, nanos];
    }, "hrtime"), { bigint: /* @__PURE__ */ __name(function bigint() {
      return BigInt(Date.now() * 1e6);
    }, "bigint") });
  }
});

// node_modules/unenv/dist/runtime/node/internal/tty/read-stream.mjs
import { Socket } from "node:net";
var ReadStream;
var init_read_stream = __esm({
  "node_modules/unenv/dist/runtime/node/internal/tty/read-stream.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    ReadStream = class extends Socket {
      fd;
      constructor(fd) {
        super();
        this.fd = fd;
      }
      isRaw = false;
      setRawMode(mode) {
        this.isRaw = mode;
        return this;
      }
      isTTY = false;
    };
    __name(ReadStream, "ReadStream");
  }
});

// node_modules/unenv/dist/runtime/node/internal/tty/write-stream.mjs
import { Socket as Socket2 } from "node:net";
var WriteStream;
var init_write_stream = __esm({
  "node_modules/unenv/dist/runtime/node/internal/tty/write-stream.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    WriteStream = class extends Socket2 {
      fd;
      constructor(fd) {
        super();
        this.fd = fd;
      }
      clearLine(dir3, callback) {
        callback && callback();
        return false;
      }
      clearScreenDown(callback) {
        callback && callback();
        return false;
      }
      cursorTo(x, y, callback) {
        callback && typeof callback === "function" && callback();
        return false;
      }
      moveCursor(dx, dy, callback) {
        callback && callback();
        return false;
      }
      getColorDepth(env2) {
        return 1;
      }
      hasColors(count3, env2) {
        return false;
      }
      getWindowSize() {
        return [this.columns, this.rows];
      }
      columns = 80;
      rows = 24;
      isTTY = false;
    };
    __name(WriteStream, "WriteStream");
  }
});

// node_modules/unenv/dist/runtime/node/tty.mjs
var init_tty = __esm({
  "node_modules/unenv/dist/runtime/node/tty.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_read_stream();
    init_write_stream();
  }
});

// node_modules/unenv/dist/runtime/node/internal/process/process.mjs
import { EventEmitter } from "node:events";
var Process;
var init_process = __esm({
  "node_modules/unenv/dist/runtime/node/internal/process/process.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_tty();
    init_utils();
    Process = class extends EventEmitter {
      env;
      hrtime;
      nextTick;
      constructor(impl) {
        super();
        this.env = impl.env;
        this.hrtime = impl.hrtime;
        this.nextTick = impl.nextTick;
        for (const prop of [...Object.getOwnPropertyNames(Process.prototype), ...Object.getOwnPropertyNames(EventEmitter.prototype)]) {
          const value = this[prop];
          if (typeof value === "function") {
            this[prop] = value.bind(this);
          }
        }
      }
      emitWarning(warning, type, code) {
        console.warn(`${code ? `[${code}] ` : ""}${type ? `${type}: ` : ""}${warning}`);
      }
      emit(...args) {
        return super.emit(...args);
      }
      listeners(eventName) {
        return super.listeners(eventName);
      }
      #stdin;
      #stdout;
      #stderr;
      get stdin() {
        return this.#stdin ??= new ReadStream(0);
      }
      get stdout() {
        return this.#stdout ??= new WriteStream(1);
      }
      get stderr() {
        return this.#stderr ??= new WriteStream(2);
      }
      #cwd = "/";
      chdir(cwd2) {
        this.#cwd = cwd2;
      }
      cwd() {
        return this.#cwd;
      }
      arch = "";
      platform = "";
      argv = [];
      argv0 = "";
      execArgv = [];
      execPath = "";
      title = "";
      pid = 200;
      ppid = 100;
      get version() {
        return "";
      }
      get versions() {
        return {};
      }
      get allowedNodeEnvironmentFlags() {
        return /* @__PURE__ */ new Set();
      }
      get sourceMapsEnabled() {
        return false;
      }
      get debugPort() {
        return 0;
      }
      get throwDeprecation() {
        return false;
      }
      get traceDeprecation() {
        return false;
      }
      get features() {
        return {};
      }
      get release() {
        return {};
      }
      get connected() {
        return false;
      }
      get config() {
        return {};
      }
      get moduleLoadList() {
        return [];
      }
      constrainedMemory() {
        return 0;
      }
      availableMemory() {
        return 0;
      }
      uptime() {
        return 0;
      }
      resourceUsage() {
        return {};
      }
      ref() {
      }
      unref() {
      }
      umask() {
        throw createNotImplementedError("process.umask");
      }
      getBuiltinModule() {
        return void 0;
      }
      getActiveResourcesInfo() {
        throw createNotImplementedError("process.getActiveResourcesInfo");
      }
      exit() {
        throw createNotImplementedError("process.exit");
      }
      reallyExit() {
        throw createNotImplementedError("process.reallyExit");
      }
      kill() {
        throw createNotImplementedError("process.kill");
      }
      abort() {
        throw createNotImplementedError("process.abort");
      }
      dlopen() {
        throw createNotImplementedError("process.dlopen");
      }
      setSourceMapsEnabled() {
        throw createNotImplementedError("process.setSourceMapsEnabled");
      }
      loadEnvFile() {
        throw createNotImplementedError("process.loadEnvFile");
      }
      disconnect() {
        throw createNotImplementedError("process.disconnect");
      }
      cpuUsage() {
        throw createNotImplementedError("process.cpuUsage");
      }
      setUncaughtExceptionCaptureCallback() {
        throw createNotImplementedError("process.setUncaughtExceptionCaptureCallback");
      }
      hasUncaughtExceptionCaptureCallback() {
        throw createNotImplementedError("process.hasUncaughtExceptionCaptureCallback");
      }
      initgroups() {
        throw createNotImplementedError("process.initgroups");
      }
      openStdin() {
        throw createNotImplementedError("process.openStdin");
      }
      assert() {
        throw createNotImplementedError("process.assert");
      }
      binding() {
        throw createNotImplementedError("process.binding");
      }
      permission = { has: /* @__PURE__ */ notImplemented("process.permission.has") };
      report = {
        directory: "",
        filename: "",
        signal: "SIGUSR2",
        compact: false,
        reportOnFatalError: false,
        reportOnSignal: false,
        reportOnUncaughtException: false,
        getReport: /* @__PURE__ */ notImplemented("process.report.getReport"),
        writeReport: /* @__PURE__ */ notImplemented("process.report.writeReport")
      };
      finalization = {
        register: /* @__PURE__ */ notImplemented("process.finalization.register"),
        unregister: /* @__PURE__ */ notImplemented("process.finalization.unregister"),
        registerBeforeExit: /* @__PURE__ */ notImplemented("process.finalization.registerBeforeExit")
      };
      memoryUsage = Object.assign(() => ({
        arrayBuffers: 0,
        rss: 0,
        external: 0,
        heapTotal: 0,
        heapUsed: 0
      }), { rss: () => 0 });
      mainModule = void 0;
      domain = void 0;
      send = void 0;
      exitCode = void 0;
      channel = void 0;
      getegid = void 0;
      geteuid = void 0;
      getgid = void 0;
      getgroups = void 0;
      getuid = void 0;
      setegid = void 0;
      seteuid = void 0;
      setgid = void 0;
      setgroups = void 0;
      setuid = void 0;
      _events = void 0;
      _eventsCount = void 0;
      _exiting = void 0;
      _maxListeners = void 0;
      _debugEnd = void 0;
      _debugProcess = void 0;
      _fatalException = void 0;
      _getActiveHandles = void 0;
      _getActiveRequests = void 0;
      _kill = void 0;
      _preload_modules = void 0;
      _rawDebug = void 0;
      _startProfilerIdleNotifier = void 0;
      _stopProfilerIdleNotifier = void 0;
      _tickCallback = void 0;
      _disconnect = void 0;
      _handleQueue = void 0;
      _pendingMessage = void 0;
      _channel = void 0;
      _send = void 0;
      _linkedBinding = void 0;
    };
    __name(Process, "Process");
  }
});

// node_modules/@cloudflare/unenv-preset/dist/runtime/node/process.mjs
var globalProcess, getBuiltinModule, exit, platform, nextTick, unenvProcess, abort, addListener, allowedNodeEnvironmentFlags, hasUncaughtExceptionCaptureCallback, setUncaughtExceptionCaptureCallback, loadEnvFile, sourceMapsEnabled, arch, argv, argv0, chdir, config, connected, constrainedMemory, availableMemory, cpuUsage, cwd, debugPort, dlopen, disconnect, emit, emitWarning, env, eventNames, execArgv, execPath, finalization, features, getActiveResourcesInfo, getMaxListeners, hrtime3, kill, listeners, listenerCount, memoryUsage, on, off, once, pid, ppid, prependListener, prependOnceListener, rawListeners, release, removeAllListeners, removeListener, report, resourceUsage, setMaxListeners, setSourceMapsEnabled, stderr, stdin, stdout, title, throwDeprecation, traceDeprecation, umask, uptime, version, versions, domain, initgroups, moduleLoadList, reallyExit, openStdin, assert2, binding, send, exitCode, channel, getegid, geteuid, getgid, getgroups, getuid, setegid, seteuid, setgid, setgroups, setuid, permission, mainModule, _events, _eventsCount, _exiting, _maxListeners, _debugEnd, _debugProcess, _fatalException, _getActiveHandles, _getActiveRequests, _kill, _preload_modules, _rawDebug, _startProfilerIdleNotifier, _stopProfilerIdleNotifier, _tickCallback, _disconnect, _handleQueue, _pendingMessage, _channel, _send, _linkedBinding, _process, process_default;
var init_process2 = __esm({
  "node_modules/@cloudflare/unenv-preset/dist/runtime/node/process.mjs"() {
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    init_hrtime();
    init_process();
    globalProcess = globalThis["process"];
    getBuiltinModule = globalProcess.getBuiltinModule;
    ({ exit, platform, nextTick } = getBuiltinModule(
      "node:process"
    ));
    unenvProcess = new Process({
      env: globalProcess.env,
      hrtime,
      nextTick
    });
    ({
      abort,
      addListener,
      allowedNodeEnvironmentFlags,
      hasUncaughtExceptionCaptureCallback,
      setUncaughtExceptionCaptureCallback,
      loadEnvFile,
      sourceMapsEnabled,
      arch,
      argv,
      argv0,
      chdir,
      config,
      connected,
      constrainedMemory,
      availableMemory,
      cpuUsage,
      cwd,
      debugPort,
      dlopen,
      disconnect,
      emit,
      emitWarning,
      env,
      eventNames,
      execArgv,
      execPath,
      finalization,
      features,
      getActiveResourcesInfo,
      getMaxListeners,
      hrtime: hrtime3,
      kill,
      listeners,
      listenerCount,
      memoryUsage,
      on,
      off,
      once,
      pid,
      ppid,
      prependListener,
      prependOnceListener,
      rawListeners,
      release,
      removeAllListeners,
      removeListener,
      report,
      resourceUsage,
      setMaxListeners,
      setSourceMapsEnabled,
      stderr,
      stdin,
      stdout,
      title,
      throwDeprecation,
      traceDeprecation,
      umask,
      uptime,
      version,
      versions,
      domain,
      initgroups,
      moduleLoadList,
      reallyExit,
      openStdin,
      assert: assert2,
      binding,
      send,
      exitCode,
      channel,
      getegid,
      geteuid,
      getgid,
      getgroups,
      getuid,
      setegid,
      seteuid,
      setgid,
      setgroups,
      setuid,
      permission,
      mainModule,
      _events,
      _eventsCount,
      _exiting,
      _maxListeners,
      _debugEnd,
      _debugProcess,
      _fatalException,
      _getActiveHandles,
      _getActiveRequests,
      _kill,
      _preload_modules,
      _rawDebug,
      _startProfilerIdleNotifier,
      _stopProfilerIdleNotifier,
      _tickCallback,
      _disconnect,
      _handleQueue,
      _pendingMessage,
      _channel,
      _send,
      _linkedBinding
    } = unenvProcess);
    _process = {
      abort,
      addListener,
      allowedNodeEnvironmentFlags,
      hasUncaughtExceptionCaptureCallback,
      setUncaughtExceptionCaptureCallback,
      loadEnvFile,
      sourceMapsEnabled,
      arch,
      argv,
      argv0,
      chdir,
      config,
      connected,
      constrainedMemory,
      availableMemory,
      cpuUsage,
      cwd,
      debugPort,
      dlopen,
      disconnect,
      emit,
      emitWarning,
      env,
      eventNames,
      execArgv,
      execPath,
      exit,
      finalization,
      features,
      getBuiltinModule,
      getActiveResourcesInfo,
      getMaxListeners,
      hrtime: hrtime3,
      kill,
      listeners,
      listenerCount,
      memoryUsage,
      nextTick,
      on,
      off,
      once,
      pid,
      platform,
      ppid,
      prependListener,
      prependOnceListener,
      rawListeners,
      release,
      removeAllListeners,
      removeListener,
      report,
      resourceUsage,
      setMaxListeners,
      setSourceMapsEnabled,
      stderr,
      stdin,
      stdout,
      title,
      throwDeprecation,
      traceDeprecation,
      umask,
      uptime,
      version,
      versions,
      // @ts-expect-error old API
      domain,
      initgroups,
      moduleLoadList,
      reallyExit,
      openStdin,
      assert: assert2,
      binding,
      send,
      exitCode,
      channel,
      getegid,
      geteuid,
      getgid,
      getgroups,
      getuid,
      setegid,
      seteuid,
      setgid,
      setgroups,
      setuid,
      permission,
      mainModule,
      _events,
      _eventsCount,
      _exiting,
      _maxListeners,
      _debugEnd,
      _debugProcess,
      _fatalException,
      _getActiveHandles,
      _getActiveRequests,
      _kill,
      _preload_modules,
      _rawDebug,
      _startProfilerIdleNotifier,
      _stopProfilerIdleNotifier,
      _tickCallback,
      _disconnect,
      _handleQueue,
      _pendingMessage,
      _channel,
      _send,
      _linkedBinding
    };
    process_default = _process;
  }
});

// node_modules/wrangler/_virtual_unenv_global_polyfill-@cloudflare-unenv-preset-node-process
var init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process = __esm({
  "node_modules/wrangler/_virtual_unenv_global_polyfill-@cloudflare-unenv-preset-node-process"() {
    init_process2();
    globalThis.process = process_default;
  }
});

// src/db.ts
var db_exports = {};
__export(db_exports, {
  Db: () => Db,
  createDb: () => createDb
});
function createDb(d1) {
  return new Db(d1);
}
var Db;
var init_db = __esm({
  "src/db.ts"() {
    "use strict";
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
    init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
    init_performance2();
    Db = class {
      constructor(d1) {
        this.d1 = d1;
      }
      /** 查询多行 */
      async query(sql, params = []) {
        const stmt = this.d1.prepare(sql);
        const bound = params.length ? stmt.bind(...params) : stmt;
        const res = await bound.all();
        return res.results ?? [];
      }
      /** 查询单行 */
      async queryOne(sql, params = []) {
        const stmt = this.d1.prepare(sql);
        const bound = params.length ? stmt.bind(...params) : stmt;
        const row = await bound.first();
        return row ?? null;
      }
      /** 查询单个标量值 */
      async scalar(sql, params = []) {
        const row = await this.queryOne(sql, params);
        if (!row)
          return null;
        const keys = Object.keys(row);
        return keys.length ? row[keys[0]] : null;
      }
      /** 执行写入，返回 last_row_id 与变更行数 */
      async execute(sql, params = []) {
        const stmt = this.d1.prepare(sql);
        const bound = params.length ? stmt.bind(...params) : stmt;
        const res = await bound.run();
        return {
          lastRowId: Number(res.meta.last_row_id ?? 0),
          changes: Number(res.meta.changes ?? 0)
        };
      }
      /** 批量执行（同一条 SQL 多次） */
      async batch(statements) {
        return this.d1.batch(statements);
      }
      /** 分页查询：自动执行 COUNT */
      async paginate(baseSql, params, page, pageSize) {
        const countSql = `SELECT COUNT(*) AS n FROM (${baseSql})`;
        const total = Number(await this.scalar(countSql, params) ?? 0);
        const offset = (page - 1) * pageSize;
        const items = await this.query(`${baseSql} LIMIT ? OFFSET ?`, [...params, pageSize, offset]);
        return { items, total };
      }
      /** 检查某表是否有某列（用于 schema 迁移兼容） */
      async hasColumn(table3, column) {
        try {
          const rows = await this.query(`PRAGMA table_info(${table3})`);
          return rows.some((r) => r.name === column);
        } catch {
          return false;
        }
      }
      /** 检查表是否存在 */
      async hasTable(table3) {
        const row = await this.queryOne(
          `SELECT name FROM sqlite_master WHERE type='table' AND name = ?`,
          [table3]
        );
        return !!row;
      }
      /** 记录系统日志（失败不抛出，避免影响主流程） */
      async log(level, message, context2, userId2) {
        try {
          await this.execute(
            `INSERT INTO system_logs (level, message, context, user_id) VALUES (?, ?, ?, ?)`,
            [level, message, context2 ? JSON.stringify(context2) : null, userId2 ?? null]
          );
        } catch {
        }
      }
    };
    __name(Db, "Db");
    __name(createDb, "createDb");
  }
});

// src/index.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();

// src/router.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
var Router = class {
  compiled = [];
  add(route) {
    const { regex, keys, isWildcard, literalCount } = compilePattern(route.pattern);
    this.compiled.push({ route, regex, keys, isWildcard, literalCount });
    return this;
  }
  addAll(routes) {
    for (const r of routes)
      this.add(r);
    return this;
  }
  /** 查找匹配路由；同方法内按「具体度」排序后取第一个 */
  match(method, path) {
    const candidates = this.compiled.filter(
      (c) => c.route.method === method && c.regex.test(path)
    );
    if (candidates.length === 0)
      return null;
    candidates.sort((a, b) => {
      if (a.isWildcard !== b.isWildcard)
        return a.isWildcard ? 1 : -1;
      return b.literalCount - a.literalCount;
    });
    const chosen = candidates[0];
    const m = chosen.regex.exec(path);
    const params = {};
    if (m) {
      chosen.keys.forEach((key, i) => {
        const v = m[i + 1];
        if (v !== void 0)
          params[key] = decodeURIComponent(v);
      });
    }
    return { route: chosen.route, params };
  }
  /** 列出已注册路由（调试用） */
  list() {
    return this.compiled.map((c) => ({
      method: c.route.method,
      pattern: c.route.pattern,
      auth: c.route.auth ?? "none"
    }));
  }
};
__name(Router, "Router");
function compilePattern(pattern) {
  const keys = [];
  let isWildcard = false;
  let literalCount = 0;
  const segments = pattern.split("/").filter(Boolean);
  const parts = [];
  for (const seg of segments) {
    if (seg === "*") {
      isWildcard = true;
      parts.push("(.*)");
      keys.push("wildcard");
    } else if (seg.startsWith(":")) {
      parts.push("([^/]+)");
      keys.push(seg.slice(1));
    } else if (seg.startsWith("{") && seg.endsWith("}")) {
      parts.push("([^/]+)");
      keys.push(seg.slice(1, -1));
    } else {
      literalCount++;
      parts.push(seg.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"));
    }
  }
  const regex = new RegExp(`^/${parts.join("/")}/?$`);
  return { regex, keys, isWildcard, literalCount };
}
__name(compilePattern, "compilePattern");

// src/middleware.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();

// src/auth.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
var PBKDF2_ITERATIONS = 1e5;
var PBKDF2_PREFIX = "pbkdf2";
function toHex(buf) {
  const bytes = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  return Array.from(bytes).map((b) => b.toString(16).padStart(2, "0")).join("");
}
__name(toHex, "toHex");
function fromHex(hex) {
  const out = new Uint8Array(hex.length / 2);
  for (let i = 0; i < out.length; i++) {
    out[i] = parseInt(hex.substr(i * 2, 2), 16);
  }
  return out;
}
__name(fromHex, "fromHex");
async function hashPassword(password) {
  const salt = crypto.getRandomValues(new Uint8Array(16));
  const key = await crypto.subtle.importKey(
    "raw",
    new TextEncoder().encode(password),
    "PBKDF2",
    false,
    ["deriveBits"]
  );
  const bits = await crypto.subtle.deriveBits(
    { name: "PBKDF2", salt, iterations: PBKDF2_ITERATIONS, hash: "SHA-256" },
    key,
    256
  );
  return `${PBKDF2_PREFIX}$${PBKDF2_ITERATIONS}$${toHex(salt)}$${toHex(bits)}`;
}
__name(hashPassword, "hashPassword");
async function verifyPbkdf2(password, stored) {
  const parts = stored.split("$");
  if (parts.length !== 4)
    return false;
  const iterations = parseInt(parts[1], 10);
  const salt = fromHex(parts[2]);
  const expected = parts[3];
  const key = await crypto.subtle.importKey(
    "raw",
    new TextEncoder().encode(password),
    "PBKDF2",
    false,
    ["deriveBits"]
  );
  const bits = await crypto.subtle.deriveBits(
    { name: "PBKDF2", salt, iterations, hash: "SHA-256" },
    key,
    256
  );
  return constantTimeEqual(toHex(bits), expected);
}
__name(verifyPbkdf2, "verifyPbkdf2");
async function sha256Hex(input) {
  const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(input));
  return toHex(digest);
}
__name(sha256Hex, "sha256Hex");
function constantTimeEqual(a, b) {
  if (a.length !== b.length)
    return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) {
    diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  }
  return diff === 0;
}
__name(constantTimeEqual, "constantTimeEqual");
async function verifyPassword(password, stored) {
  if (!stored)
    return false;
  if (stored.startsWith(`${PBKDF2_PREFIX}$`)) {
    return verifyPbkdf2(password, stored);
  }
  if (stored.startsWith("$2")) {
    return verifyBcryptCompat(password, stored);
  }
  if (/^[0-9a-f]{64}$/i.test(stored)) {
    return constantTimeEqual(await sha256Hex(password), stored.toLowerCase());
  }
  return constantTimeEqual(password, stored);
}
__name(verifyPassword, "verifyPassword");
function verifyBcryptCompat(_password, _stored) {
  return false;
}
__name(verifyBcryptCompat, "verifyBcryptCompat");
function base64UrlEncode(data) {
  const bytes = typeof data === "string" ? new TextEncoder().encode(data) : data;
  let binary = "";
  for (let i = 0; i < bytes.length; i++)
    binary += String.fromCharCode(bytes[i]);
  return btoa(binary).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}
__name(base64UrlEncode, "base64UrlEncode");
function base64UrlDecode(str11) {
  const pad = str11.length % 4 === 0 ? "" : "=".repeat(4 - str11.length % 4);
  const b64 = str11.replace(/-/g, "+").replace(/_/g, "/") + pad;
  return atob(b64);
}
__name(base64UrlDecode, "base64UrlDecode");
function resolveSecret(secret) {
  if (secret && secret.length >= 32)
    return secret;
  if (secret && secret.length > 0) {
    return `inkclock:${secret}:${"0".repeat(Math.max(0, 32 - secret.length))}`;
  }
  console.warn("[auth] JWT_SECRET \u672A\u914D\u7F6E\uFF0C\u4F7F\u7528\u5F00\u53D1\u56DE\u9000\u5BC6\u94A5\u3002\u751F\u4EA7\u73AF\u5883\u8BF7\u6CE8\u5165 32 \u4F4D\u4EE5\u4E0A\u5BC6\u94A5\u3002");
  return "inkclock-dev-only-fallback-secret-key-do-not-use-in-production";
}
__name(resolveSecret, "resolveSecret");
async function signJwt(payload, secret, expiresInSec = 86400) {
  const key0 = resolveSecret(secret);
  const header = { alg: "HS256", typ: "JWT" };
  const now = Math.floor(Date.now() / 1e3);
  const full = { ...payload, iat: now, exp: now + expiresInSec };
  const h = base64UrlEncode(JSON.stringify(header));
  const p = base64UrlEncode(JSON.stringify(full));
  const signingInput = `${h}.${p}`;
  const key = await crypto.subtle.importKey(
    "raw",
    new TextEncoder().encode(key0),
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign"]
  );
  const sig = await crypto.subtle.sign("HMAC", key, new TextEncoder().encode(signingInput));
  return `${signingInput}.${base64UrlEncode(new Uint8Array(sig))}`;
}
__name(signJwt, "signJwt");
async function verifyJwt(token, secret) {
  try {
    const parts = token.split(".");
    if (parts.length !== 3)
      return null;
    const [h, p, s] = parts;
    const key = await crypto.subtle.importKey(
      "raw",
      new TextEncoder().encode(resolveSecret(secret)),
      { name: "HMAC", hash: "SHA-256" },
      false,
      ["verify"]
    );
    const pad = s.length % 4 === 0 ? "" : "=".repeat(4 - s.length % 4);
    const b64 = s.replace(/-/g, "+").replace(/_/g, "/") + pad;
    const sigBytes = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
    const valid = await crypto.subtle.verify(
      "HMAC",
      key,
      sigBytes,
      new TextEncoder().encode(`${h}.${p}`)
    );
    if (!valid)
      return null;
    const payload = JSON.parse(base64UrlDecode(p));
    const now = Math.floor(Date.now() / 1e3);
    if (payload.exp && payload.exp < now)
      return null;
    return payload;
  } catch {
    return null;
  }
}
__name(verifyJwt, "verifyJwt");

// src/middleware.ts
function extractBearer(req) {
  const h = req.headers.get("Authorization") ?? "";
  const m = h.match(/^Bearer\s+(.+)$/i);
  return m ? m[1].trim() : "";
}
__name(extractBearer, "extractBearer");
function extractApiKey(req, url) {
  const h = req.headers.get("X-API-Key");
  if (h)
    return h.trim();
  return (url.searchParams.get("api_key") || "").trim();
}
__name(extractApiKey, "extractApiKey");
async function authenticate(ctx, mode) {
  if (mode === "none")
    return { ok: true };
  const { req, env: env2, url } = ctx;
  const bearer = extractBearer(req);
  if (bearer) {
    const payload = await verifyJwt(bearer, env2.JWT_SECRET);
    if (payload) {
      const user = {
        id: payload.sub,
        username: payload.username,
        is_admin: !!payload.is_admin
      };
      if (mode === "admin" && !user.is_admin) {
        return { ok: false, error: "\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", status: 403 };
      }
      return { ok: true, user };
    }
  }
  const apiKey = extractApiKey(req, url);
  if (apiKey) {
    const expected = (env2.API_KEY ?? "").trim();
    if (expected && constantTimeEqual(apiKey, expected)) {
      if (mode === "admin") {
        return { ok: false, error: "API Key \u4E0D\u5177\u5907\u7BA1\u7406\u5458\u6743\u9650", status: 403 };
      }
      return { ok: true };
    }
  }
  return { ok: false, error: "\u672A\u6388\u6743\uFF1A\u7F3A\u5C11\u6709\u6548\u7684\u767B\u5F55\u51ED\u8BC1", status: 401 };
}
__name(authenticate, "authenticate");

// src/response.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
var BASE_HEADERS = {
  "Content-Type": "application/json; charset=utf-8",
  "Cache-Control": "no-store",
  "X-Content-Type-Options": "nosniff"
};
function withCors(headers, origin = "*") {
  return {
    ...headers,
    "Access-Control-Allow-Origin": origin,
    "Access-Control-Allow-Headers": "Content-Type, X-API-Key, Authorization",
    "Access-Control-Allow-Methods": "GET, POST, PUT, DELETE, OPTIONS",
    "Access-Control-Max-Age": "86400"
  };
}
__name(withCors, "withCors");
function ok(data, message = "success", status2 = 200, origin = "*") {
  const body2 = {
    success: true,
    message,
    data,
    timestamp: Math.floor(Date.now() / 1e3)
  };
  return new Response(JSON.stringify(body2), {
    status: status2,
    headers: withCors(BASE_HEADERS, origin)
  });
}
__name(ok, "ok");
function fail(message, status2 = 400, errorCode = "ERROR", origin = "*") {
  const body2 = {
    success: false,
    message,
    error_code: errorCode,
    timestamp: Math.floor(Date.now() / 1e3)
  };
  return new Response(JSON.stringify(body2), {
    status: status2,
    headers: withCors(BASE_HEADERS, origin)
  });
}
__name(fail, "fail");
function paginated(items, total, page, pageSize, origin = "*") {
  const data = {
    items,
    total,
    page,
    page_size: pageSize,
    total_pages: Math.max(1, Math.ceil(total / pageSize))
  };
  return ok(data, "success", 200, origin);
}
__name(paginated, "paginated");
function preflight(origin = "*") {
  return new Response(null, { status: 204, headers: withCors({}, origin) });
}
__name(preflight, "preflight");
function parsePagination(query) {
  const rawPage = parseInt(query.get("page") ?? "1", 10);
  const rawSize = parseInt(query.get("page_size") ?? query.get("limit") ?? "20", 10);
  const page = Number.isFinite(rawPage) && rawPage > 0 ? rawPage : 1;
  const pageSize = Number.isFinite(rawSize) && rawSize > 0 ? Math.min(rawSize, 200) : 20;
  return { page, pageSize, offset: (page - 1) * pageSize };
}
__name(parsePagination, "parsePagination");

// src/controllers/user.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db(ctx) {
  return createDb(ctx.env.DB);
}
__name(db, "db");
function body(ctx) {
  return ctx.body ?? {};
}
__name(body, "body");
function str(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str, "str");
function validatePassword(pwd) {
  if (pwd.length < 8)
    return "\u5BC6\u7801\u957F\u5EA6\u81F3\u5C11 8 \u4F4D";
  if (!/[A-Za-z]/.test(pwd))
    return "\u5BC6\u7801\u5FC5\u987B\u5305\u542B\u5B57\u6BCD";
  if (!/\d/.test(pwd))
    return "\u5BC6\u7801\u5FC5\u987B\u5305\u542B\u6570\u5B57";
  return null;
}
__name(validatePassword, "validatePassword");
async function register(ctx) {
  const d = db(ctx);
  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);
  const email = str(b.email);
  if (!username || username.length < 3)
    return fail("\u7528\u6237\u540D\u81F3\u5C11 3 \u4E2A\u5B57\u7B26", 400, "VALIDATION");
  if (!password)
    return fail("\u5BC6\u7801\u4E0D\u80FD\u4E3A\u7A7A", 400, "VALIDATION");
  const pwdErr = validatePassword(password);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const exists = await d.queryOne(`SELECT id FROM users WHERE username = ?`, [username]);
  if (exists)
    return fail("\u7528\u6237\u540D\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const hash = await hashPassword(password);
  const count3 = await d.scalar(`SELECT COUNT(*) FROM users`);
  const isAdmin = (count3 ?? 0) === 0 ? 1 : 0;
  const apiKey = await sha256Hex(`${username}:${Date.now()}:${Math.random()}`);
  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, email, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, ?, ?, 1)`,
    [username, email || null, hash, apiKey, isAdmin]
  );
  return ok({ id: lastRowId, username, is_admin: !!isAdmin }, "\u6CE8\u518C\u6210\u529F", 201);
}
__name(register, "register");
async function login(ctx) {
  const d = db(ctx);
  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);
  if (!username || !password)
    return fail("\u7528\u6237\u540D\u548C\u5BC6\u7801\u4E0D\u80FD\u4E3A\u7A7A", 400, "VALIDATION");
  const user = await d.queryOne(
    `SELECT id, username, password_hash, is_admin, status, must_change_password
       FROM users WHERE username = ?`,
    [username]
  );
  if (!user)
    return fail("\u7528\u6237\u540D\u6216\u5BC6\u7801\u9519\u8BEF", 401, "INVALID_CREDENTIALS");
  if (user.status !== 1)
    return fail("\u8D26\u53F7\u5DF2\u88AB\u7981\u7528", 403, "ACCOUNT_DISABLED");
  const valid = await verifyPassword(password, user.password_hash);
  if (!valid)
    return fail("\u7528\u6237\u540D\u6216\u5BC6\u7801\u9519\u8BEF", 401, "INVALID_CREDENTIALS");
  await d.execute(`UPDATE users SET last_login = datetime('now') WHERE id = ?`, [user.id]);
  const token = await signJwt(
    { sub: user.id, username: user.username, is_admin: !!user.is_admin },
    ctx.env.JWT_SECRET
  );
  return ok({
    token,
    user: {
      id: user.id,
      username: user.username,
      is_admin: !!user.is_admin,
      must_change_password: !!user.must_change_password
    }
  }, "\u767B\u5F55\u6210\u529F");
}
__name(login, "login");
async function createFirstAdmin(ctx) {
  const d = db(ctx);
  const count3 = await d.scalar(`SELECT COUNT(*) FROM users`);
  if ((count3 ?? 0) > 0)
    return fail("\u7BA1\u7406\u5458\u5DF2\u5B58\u5728", 409, "ALREADY_INITIALIZED");
  const b = body(ctx);
  const username = str(b.username) || "admin";
  const password = str(b.password);
  if (!password)
    return fail("\u5BC6\u7801\u4E0D\u80FD\u4E3A\u7A7A", 400, "VALIDATION");
  const pwdErr = validatePassword(password);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const hash = await hashPassword(password);
  const apiKey = await sha256Hex(`admin:${Date.now()}`);
  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, 1, 1)`,
    [username, hash, apiKey]
  );
  return ok({ id: lastRowId, username }, "\u7BA1\u7406\u5458\u521B\u5EFA\u6210\u529F", 201);
}
__name(createFirstAdmin, "createFirstAdmin");
async function checkUsers(ctx) {
  const d = db(ctx);
  const rows = await d.query(
    `SELECT id, username, is_admin FROM users`
  );
  if (rows.length === 0)
    return ok({ exist: false, count: 0 });
  return ok({ exist: true, count: rows.length, users: rows });
}
__name(checkUsers, "checkUsers");
function needUser(ctx) {
  if (!ctx.user)
    return fail("\u9700\u8981\u767B\u5F55", 401, "UNAUTHORIZED");
  return ctx.user;
}
__name(needUser, "needUser");
async function getInfo(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT id, username, email, is_admin, status, last_login, created_at
       FROM users WHERE id = ?`,
    [u.id]
  );
  if (!row)
    return fail("\u7528\u6237\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getInfo, "getInfo");
async function getProfile(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT id, username, email, is_admin, last_login, created_at FROM users WHERE id = ?`,
    [u.id]
  );
  return ok(row);
}
__name(getProfile, "getProfile");
async function updateProfile(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const b = body(ctx);
  const d = db(ctx);
  const email = str(b.email);
  if (email && !/^[^@\s]+@[^@\s]+\.[^@\s]+$/.test(email)) {
    return fail("\u90AE\u7BB1\u683C\u5F0F\u4E0D\u6B63\u786E", 400, "VALIDATION");
  }
  await d.execute(`UPDATE users SET email = ?, updated_at = datetime('now') WHERE id = ?`, [
    email || null,
    u.id
  ]);
  return ok(null, "\u8D44\u6599\u5DF2\u66F4\u65B0");
}
__name(updateProfile, "updateProfile");
async function getDevices(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  const rows = await d.query(
    `SELECT d.*, ud.nickname, ud.bound_at
       FROM user_devices ud
       JOIN devices d ON d.device_id = ud.device_id
      WHERE ud.user_id = ?
      ORDER BY ud.bound_at DESC`,
    [u.id]
  );
  return ok(rows);
}
__name(getDevices, "getDevices");
async function bindDevice(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const b = body(ctx);
  const deviceId = str(b.device_id);
  const nickname = str(b.nickname);
  if (!deviceId)
    return fail("\u7F3A\u5C11 device_id", 400, "VALIDATION");
  const d = db(ctx);
  const dev = await d.queryOne(`SELECT device_id FROM devices WHERE device_id = ?`, [deviceId]);
  if (!dev)
    return fail("\u8BBE\u5907\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const existing = await d.queryOne(
    `SELECT id FROM user_devices WHERE user_id = ? AND device_id = ?`,
    [u.id, deviceId]
  );
  if (existing)
    return fail("\u8BE5\u8BBE\u5907\u5DF2\u7ED1\u5B9A", 409, "DUPLICATE");
  await d.execute(`INSERT INTO user_devices (user_id, device_id, nickname) VALUES (?, ?, ?)`, [
    u.id,
    deviceId,
    nickname || null
  ]);
  await d.execute(`UPDATE devices SET user_id = ? WHERE device_id = ?`, [u.id, deviceId]);
  return ok(null, "\u7ED1\u5B9A\u6210\u529F", 201);
}
__name(bindDevice, "bindDevice");
async function unbindDevice(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const deviceId = str(body(ctx).device_id);
  if (!deviceId)
    return fail("\u7F3A\u5C11 device_id", 400, "VALIDATION");
  const d = db(ctx);
  const { changes } = await d.execute(
    `DELETE FROM user_devices WHERE user_id = ? AND device_id = ?`,
    [u.id, deviceId]
  );
  if (changes === 0)
    return fail("\u672A\u627E\u5230\u7ED1\u5B9A\u5173\u7CFB", 404, "NOT_FOUND");
  return ok(null, "\u89E3\u7ED1\u6210\u529F");
}
__name(unbindDevice, "unbindDevice");
async function updateDeviceNickname(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const b = body(ctx);
  const deviceId = str(b.device_id);
  const nickname = str(b.nickname);
  if (!deviceId)
    return fail("\u7F3A\u5C11 device_id", 400, "VALIDATION");
  const d = db(ctx);
  const { changes } = await d.execute(
    `UPDATE user_devices SET nickname = ? WHERE user_id = ? AND device_id = ?`,
    [nickname || null, u.id, deviceId]
  );
  if (changes === 0)
    return fail("\u672A\u627E\u5230\u7ED1\u5B9A\u5173\u7CFB", 404, "NOT_FOUND");
  return ok(null, "\u6635\u79F0\u5DF2\u66F4\u65B0");
}
__name(updateDeviceNickname, "updateDeviceNickname");
async function checkPasswordChange(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT must_change_password FROM users WHERE id = ?`,
    [u.id]
  );
  return ok({ must_change_password: !!row?.must_change_password });
}
__name(checkPasswordChange, "checkPasswordChange");
async function changePassword(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const b = body(ctx);
  const oldPwd = str(b.old_password);
  const newPwd = str(b.new_password);
  if (!oldPwd || !newPwd)
    return fail("\u539F\u5BC6\u7801\u548C\u65B0\u5BC6\u7801\u4E0D\u80FD\u4E3A\u7A7A", 400, "VALIDATION");
  const pwdErr = validatePassword(newPwd);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT password_hash FROM users WHERE id = ?`,
    [u.id]
  );
  if (!row)
    return fail("\u7528\u6237\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const valid = await verifyPassword(oldPwd, row.password_hash);
  if (!valid)
    return fail("\u539F\u5BC6\u7801\u9519\u8BEF", 401, "INVALID_CREDENTIALS");
  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 0, updated_at = datetime('now')
      WHERE id = ?`,
    [await hashPassword(newPwd), u.id]
  );
  return ok(null, "\u5BC6\u7801\u5DF2\u4FEE\u6539");
}
__name(changePassword, "changePassword");
async function forceResetPassword(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  if (!u.is_admin)
    return fail("\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", 403, "FORBIDDEN");
  const b = body(ctx);
  const userId2 = Number(b.user_id);
  const newPwd = str(b.new_password);
  if (!userId2 || !newPwd)
    return fail("\u7F3A\u5C11 user_id \u6216 new_password", 400, "VALIDATION");
  const pwdErr = validatePassword(newPwd);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const d = db(ctx);
  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 1, updated_at = datetime('now')
      WHERE id = ?`,
    [await hashPassword(newPwd), userId2]
  );
  return ok(null, "\u5BC6\u7801\u5DF2\u91CD\u7F6E\uFF0C\u7528\u6237\u4E0B\u6B21\u767B\u5F55\u9700\u4FEE\u6539");
}
__name(forceResetPassword, "forceResetPassword");
async function forgotPassword(ctx) {
  const email = str(body(ctx).email);
  if (!email)
    return fail("\u7F3A\u5C11\u90AE\u7BB1", 400, "VALIDATION");
  const d = db(ctx);
  const user = await d.queryOne(`SELECT id FROM users WHERE email = ?`, [email]);
  if (user) {
    await d.log("info", `\u5BC6\u7801\u91CD\u7F6E\u8BF7\u6C42: ${email}`, { user_id: user.id });
  }
  return ok(null, "\u5982\u679C\u8BE5\u90AE\u7BB1\u5B58\u5728\uFF0C\u91CD\u7F6E\u94FE\u63A5\u5DF2\u53D1\u9001");
}
__name(forgotPassword, "forgotPassword");
async function resetPassword(ctx) {
  const b = body(ctx);
  const token = str(b.token);
  const newPwd = str(b.new_password);
  if (!token || !newPwd)
    return fail("\u7F3A\u5C11 token \u6216\u65B0\u5BC6\u7801", 400, "VALIDATION");
  const pwdErr = validatePassword(newPwd);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const d = db(ctx);
  const userId2 = Number(token);
  if (!userId2)
    return fail("\u65E0\u6548\u7684\u91CD\u7F6E\u4EE4\u724C", 400, "INVALID_TOKEN");
  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 0 WHERE id = ?`,
    [await hashPassword(newPwd), userId2]
  );
  return ok(null, "\u5BC6\u7801\u5DF2\u91CD\u7F6E");
}
__name(resetPassword, "resetPassword");
async function getSettings(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  const rows = await d.query(
    `SELECT key_name, value FROM user_settings WHERE user_id = ?`,
    [u.id]
  );
  const settings = {};
  for (const r of rows)
    settings[r.key_name] = r.value;
  return ok(settings);
}
__name(getSettings, "getSettings");
async function updateSettings(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const b = body(ctx);
  const d = db(ctx);
  const entries = Object.entries(b).filter(([k]) => k !== "id" && k !== "user_id");
  if (entries.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u8BBE\u7F6E\u9879", 400, "VALIDATION");
  for (const [k, v] of entries) {
    await d.execute(
      `INSERT INTO user_settings (user_id, key_name, value)
       VALUES (?, ?, ?)
       ON CONFLICT(user_id, key_name) DO UPDATE SET value = excluded.value, updated_at = datetime('now')`,
      [u.id, k, String(v ?? "")]
    );
  }
  return ok(null, "\u8BBE\u7F6E\u5DF2\u4FDD\u5B58");
}
__name(updateSettings, "updateSettings");
async function resetSettings(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const d = db(ctx);
  await d.execute(`DELETE FROM user_settings WHERE user_id = ?`, [u.id]);
  return ok(null, "\u8BBE\u7F6E\u5DF2\u91CD\u7F6E");
}
__name(resetSettings, "resetSettings");
async function getUsers(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  if (!u.is_admin)
    return fail("\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", 403, "FORBIDDEN");
  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const keyword = str(ctx.query.get("keyword"));
  const where = keyword ? `WHERE username LIKE ? OR email LIKE ?` : "";
  const params = keyword ? [`%${keyword}%`, `%${keyword}%`] : [];
  const { items, total } = await d.paginate(
    `SELECT id, username, email, is_admin, status, last_login, created_at
       FROM users ${where} ORDER BY id DESC`,
    params,
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getUsers, "getUsers");
async function getUser(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const id = Number(ctx.params.id);
  if (u.id !== id && !u.is_admin)
    return fail("\u65E0\u6743\u8BBF\u95EE", 403, "FORBIDDEN");
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT id, username, email, is_admin, status, last_login, created_at FROM users WHERE id = ?`,
    [id]
  );
  if (!row)
    return fail("\u7528\u6237\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getUser, "getUser");
async function addUser(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  if (!u.is_admin)
    return fail("\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", 403, "FORBIDDEN");
  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);
  const email = str(b.email);
  const isAdmin = b.is_admin ? 1 : 0;
  if (!username || username.length < 3)
    return fail("\u7528\u6237\u540D\u81F3\u5C11 3 \u4E2A\u5B57\u7B26", 400, "VALIDATION");
  const pwdErr = validatePassword(password);
  if (pwdErr)
    return fail(pwdErr, 400, "VALIDATION");
  const d = db(ctx);
  const exists = await d.queryOne(`SELECT id FROM users WHERE username = ?`, [username]);
  if (exists)
    return fail("\u7528\u6237\u540D\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const apiKey = await sha256Hex(`${username}:${Date.now()}`);
  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, email, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, ?, ?, 1)`,
    [username, email || null, await hashPassword(password), apiKey, isAdmin]
  );
  return ok({ id: lastRowId }, "\u7528\u6237\u521B\u5EFA\u6210\u529F", 201);
}
__name(addUser, "addUser");
async function updateUser(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  const id = Number(ctx.params.id);
  if (u.id !== id && !u.is_admin)
    return fail("\u65E0\u6743\u4FEE\u6539", 403, "FORBIDDEN");
  const b = body(ctx);
  const d = db(ctx);
  const fields = [];
  const params = [];
  if (b.email !== void 0) {
    fields.push("email = ?");
    params.push(str(b.email) || null);
  }
  if (u.is_admin) {
    if (b.is_admin !== void 0) {
      fields.push("is_admin = ?");
      params.push(b.is_admin ? 1 : 0);
    }
    if (b.status !== void 0) {
      fields.push("status = ?");
      params.push(Number(b.status));
    }
  }
  if (b.password !== void 0) {
    const pwdErr = validatePassword(str(b.password));
    if (pwdErr)
      return fail(pwdErr, 400, "VALIDATION");
    fields.push("password_hash = ?");
    params.push(await hashPassword(str(b.password)));
  }
  if (fields.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u5B57\u6BB5", 400, "VALIDATION");
  params.push(id);
  await d.execute(`UPDATE users SET ${fields.join(", ")}, updated_at = datetime('now') WHERE id = ?`, params);
  return ok(null, "\u7528\u6237\u5DF2\u66F4\u65B0");
}
__name(updateUser, "updateUser");
async function deleteUser(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  if (!u.is_admin)
    return fail("\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", 403, "FORBIDDEN");
  const id = Number(ctx.params.id);
  if (id === u.id)
    return fail("\u4E0D\u80FD\u5220\u9664\u81EA\u5DF1", 400, "VALIDATION");
  const d = db(ctx);
  const { changes } = await d.execute(`DELETE FROM users WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u7528\u6237\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u7528\u6237\u5DF2\u5220\u9664");
}
__name(deleteUser, "deleteUser");
async function getUserStats(ctx) {
  const u = needUser(ctx);
  if (u instanceof Response)
    return u;
  if (!u.is_admin)
    return fail("\u9700\u8981\u7BA1\u7406\u5458\u6743\u9650", 403, "FORBIDDEN");
  const d = db(ctx);
  const total = await d.scalar(`SELECT COUNT(*) FROM users`) ?? 0;
  const active = await d.scalar(`SELECT COUNT(*) FROM users WHERE status = 1`) ?? 0;
  const admins = await d.scalar(`SELECT COUNT(*) FROM users WHERE is_admin = 1`) ?? 0;
  const today = await d.scalar(
    `SELECT COUNT(*) FROM users WHERE date(created_at) = date('now')`
  ) ?? 0;
  return ok({ total, active, admins, today });
}
__name(getUserStats, "getUserStats");
var userRoutes = [
  { method: "POST", pattern: "/api/user/register", handler: register, auth: "none" },
  { method: "POST", pattern: "/api/user/login", handler: login, auth: "none" },
  { method: "POST", pattern: "/api/user/first-admin", handler: createFirstAdmin, auth: "none" },
  { method: "GET", pattern: "/api/user/exist", handler: checkUsers, auth: "none" },
  { method: "POST", pattern: "/api/user/forgot-password", handler: forgotPassword, auth: "none" },
  { method: "POST", pattern: "/api/user/reset-password", handler: resetPassword, auth: "none" },
  { method: "GET", pattern: "/api/user/info", handler: getInfo, auth: "user" },
  { method: "GET", pattern: "/api/user/profile", handler: getProfile, auth: "user" },
  { method: "PUT", pattern: "/api/user/profile", handler: updateProfile, auth: "user" },
  { method: "GET", pattern: "/api/user/devices", handler: getDevices, auth: "user" },
  { method: "POST", pattern: "/api/user/bind", handler: bindDevice, auth: "user" },
  { method: "POST", pattern: "/api/user/unbind", handler: unbindDevice, auth: "user" },
  { method: "PUT", pattern: "/api/user/device", handler: updateDeviceNickname, auth: "user" },
  { method: "GET", pattern: "/api/user/password-status", handler: checkPasswordChange, auth: "user" },
  { method: "POST", pattern: "/api/user/change-password", handler: changePassword, auth: "user" },
  { method: "POST", pattern: "/api/user/force-reset-password", handler: forceResetPassword, auth: "user" },
  { method: "GET", pattern: "/api/user/settings", handler: getSettings, auth: "user" },
  { method: "PUT", pattern: "/api/user/settings", handler: updateSettings, auth: "user" },
  { method: "POST", pattern: "/api/user/settings/reset", handler: resetSettings, auth: "user" },
  { method: "GET", pattern: "/api/user/stats", handler: getUserStats, auth: "admin" },
  { method: "GET", pattern: "/api/user", handler: getUsers, auth: "admin" },
  { method: "POST", pattern: "/api/user", handler: addUser, auth: "admin" },
  { method: "GET", pattern: "/api/user/:id", handler: getUser, auth: "user" },
  { method: "PUT", pattern: "/api/user/:id", handler: updateUser, auth: "user" },
  { method: "DELETE", pattern: "/api/user/:id", handler: deleteUser, auth: "admin" }
];

// src/controllers/device.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db2(ctx) {
  return createDb(ctx.env.DB);
}
__name(db2, "db");
function str2(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str2, "str");
function deriveDeviceId(mac) {
  const clean = mac.replace(/[^0-9a-fA-F]/g, "").toUpperCase();
  let hash = 2166136261;
  for (let i = 0; i < clean.length; i++) {
    hash ^= clean.charCodeAt(i);
    hash = Math.imul(hash, 16777619) >>> 0;
  }
  return `IC-${hash.toString(16).padStart(8, "0").toUpperCase()}`;
}
__name(deriveDeviceId, "deriveDeviceId");
async function registerDevice(ctx) {
  const d = db2(ctx);
  const b = ctx.body ?? {};
  const mac = str2(b.mac_address);
  const ip = str2(b.ip_address);
  const model = str2(b.model) || str2(b.hardware_model);
  const fwVersion = str2(b.firmware_version);
  const givenId = str2(b.device_id);
  if (!mac && !givenId)
    return fail("\u7F3A\u5C11 mac_address \u6216 device_id", 400, "VALIDATION");
  const deviceId = givenId || deriveDeviceId(mac);
  const now = (/* @__PURE__ */ new Date()).toISOString();
  const existing = await d.queryOne(
    `SELECT id FROM devices WHERE device_id = ?`,
    [deviceId]
  );
  if (existing) {
    await d.execute(
      `UPDATE devices
          SET mac_address = ?, ip_address = ?, hardware_model = ?,
              firmware_version = ?, status = 1, last_seen = ?
        WHERE device_id = ?`,
      [mac || null, ip || null, model || null, fwVersion || null, now, deviceId]
    );
  } else {
    await d.execute(
      `INSERT INTO devices
         (device_id, name, mac_address, ip_address, hardware_model, firmware_version, status, last_seen)
       VALUES (?, ?, ?, ?, ?, ?, 1, ?)`,
      [deviceId, model || deviceId, mac || null, ip || null, model || null, fwVersion || null, now]
    );
  }
  return ok({ device_id: deviceId, id: deviceId }, "\u8BBE\u5907\u5DF2\u6CE8\u518C");
}
__name(registerDevice, "registerDevice");
async function getDevices2(ctx) {
  const d = db2(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const keyword = str2(ctx.query.get("keyword"));
  const status2 = ctx.query.get("status");
  const conds = [];
  const params = [];
  if (keyword) {
    conds.push("(d.device_id LIKE ? OR d.name LIKE ? OR d.mac_address LIKE ?)");
    params.push(`%${keyword}%`, `%${keyword}%`, `%${keyword}%`);
  }
  if (status2 !== null && status2 !== "") {
    conds.push("d.status = ?");
    params.push(Number(status2));
  }
  const where = conds.length ? `WHERE ${conds.join(" AND ")}` : "";
  const { items, total } = await d.paginate(
    `SELECT d.* FROM devices d ${where} ORDER BY d.id DESC`,
    params,
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getDevices2, "getDevices");
async function getDevice(ctx) {
  const d = db2(ctx);
  const id = ctx.params.id;
  const row = /^\d+$/.test(id) ? await d.queryOne(`SELECT * FROM devices WHERE id = ?`, [Number(id)]) : await d.queryOne(`SELECT * FROM devices WHERE device_id = ?`, [id]);
  if (!row)
    return fail("\u8BBE\u5907\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const tags = await d.query(
    `SELECT t.id, t.name, t.color
       FROM device_tag_relations r JOIN device_tags t ON t.id = r.tag_id
      WHERE r.device_id = ?`,
    [id]
  );
  const groups = await d.query(
    `SELECT g.id, g.name
       FROM device_group_devices gd JOIN device_groups g ON g.id = gd.group_id
      WHERE gd.device_id = ?`,
    [id]
  );
  return ok({ ...row, tags, groups });
}
__name(getDevice, "getDevice");
async function deleteDevice(ctx) {
  const d = db2(ctx);
  const id = ctx.params.id;
  const dev = /^\d+$/.test(id) ? await d.queryOne(`SELECT device_id FROM devices WHERE id = ?`, [Number(id)]) : await d.queryOne(`SELECT device_id FROM devices WHERE device_id = ?`, [id]);
  if (!dev)
    return fail("\u8BBE\u5907\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  await d.execute(`DELETE FROM user_devices WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_group_devices WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_tag_relations WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_plugins WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM messages WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM devices WHERE device_id = ?`, [dev.device_id]);
  return ok(null, "\u8BBE\u5907\u5DF2\u5220\u9664");
}
__name(deleteDevice, "deleteDevice");
async function updateDeviceStatus(ctx) {
  const d = db2(ctx);
  const b = ctx.body ?? {};
  const deviceId = str2(b.device_id);
  if (!deviceId)
    return fail("\u7F3A\u5C11 device_id", 400, "VALIDATION");
  const status2 = b.status !== void 0 ? Number(b.status) : 1;
  const now = (/* @__PURE__ */ new Date()).toISOString();
  const { changes } = await d.execute(
    `UPDATE devices SET status = ?, last_seen = ?, ip_address = COALESCE(?, ip_address)
      WHERE device_id = ?`,
    [status2, now, str2(b.ip_address) || null, deviceId]
  );
  if (changes === 0)
    return fail("\u8BBE\u5907\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u72B6\u6001\u5DF2\u66F4\u65B0");
}
__name(updateDeviceStatus, "updateDeviceStatus");
var deviceRoutes = [
  { method: "POST", pattern: "/api/device", handler: registerDevice, auth: "device" },
  { method: "GET", pattern: "/api/device", handler: getDevices2, auth: "user" },
  { method: "POST", pattern: "/api/device/status", handler: updateDeviceStatus, auth: "device" },
  { method: "GET", pattern: "/api/device/:id", handler: getDevice, auth: "user" },
  { method: "DELETE", pattern: "/api/device/:id", handler: deleteDevice, auth: "user" }
];

// src/controllers/message.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db3(ctx) {
  return createDb(ctx.env.DB);
}
__name(db3, "db");
function str3(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str3, "str");
function mapCategory(type, explicit) {
  if (explicit !== void 0 && explicit !== null && explicit !== "") {
    return Number(explicit);
  }
  const t = String(type ?? "").toLowerCase();
  const map = { system: 1, alarm: 2, alert: 2, info: 3 };
  return map[t] ?? 3;
}
__name(mapCategory, "mapCategory");
async function sendMessage(ctx) {
  const d = db3(ctx);
  const b = ctx.body ?? {};
  const deviceId = str3(b.device_id);
  if (!deviceId)
    return fail("\u7F3A\u5C11 device_id", 400, "VALIDATION");
  const title2 = str3(b.title);
  const content = str3(b.content);
  const sender = str3(b.sender);
  const priority = Number(b.priority ?? 2);
  const category = mapCategory(b.type, b.category);
  const scheduledTime = str3(b.scheduled_time);
  const dev = await d.queryOne(`SELECT device_id FROM devices WHERE device_id = ?`, [deviceId]);
  if (!dev) {
    await d.execute(
      `INSERT INTO devices (device_id, name, status, last_seen) VALUES (?, ?, 1, ?)`,
      [deviceId, deviceId, (/* @__PURE__ */ new Date()).toISOString()]
    );
  }
  const status2 = scheduledTime ? "scheduled" : "pending";
  const { lastRowId } = await d.execute(
    `INSERT INTO messages (device_id, title, content, sender, priority, category, status, scheduled_time)
     VALUES (?, ?, ?, ?, ?, ?, ?, ?)`,
    [deviceId, title2, content, sender || null, priority, category, status2, scheduledTime || null]
  );
  return ok({ message_id: lastRowId }, "\u6D88\u606F\u5DF2\u521B\u5EFA", 201);
}
__name(sendMessage, "sendMessage");
async function getMessages(ctx) {
  const d = db3(ctx);
  const deviceId = ctx.params.deviceId;
  const { page, pageSize } = parsePagination(ctx.query);
  const { items, total } = await d.paginate(
    `SELECT * FROM messages WHERE device_id = ? ORDER BY priority ASC, created_at DESC`,
    [deviceId],
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getMessages, "getMessages");
async function getUnreadMessages(ctx) {
  const d = db3(ctx);
  const deviceId = ctx.params.deviceId;
  const rows = await d.query(
    `SELECT id, title, content, sender, priority, category, created_at
       FROM messages
      WHERE device_id = ? AND is_read = 0
      ORDER BY priority ASC, created_at DESC
      LIMIT 50`,
    [deviceId]
  );
  return ok(rows);
}
__name(getUnreadMessages, "getUnreadMessages");
async function getPendingMessages(ctx) {
  const d = db3(ctx);
  const deviceId = ctx.params.deviceId;
  const rows = await d.query(
    `SELECT id, title, content, priority, category, scheduled_time, created_at
       FROM messages
      WHERE device_id = ? AND status IN ('pending', 'scheduled')
      ORDER BY priority ASC, created_at DESC
      LIMIT 50`,
    [deviceId]
  );
  return ok(rows);
}
__name(getPendingMessages, "getPendingMessages");
async function markAsRead(ctx) {
  const d = db3(ctx);
  const deviceId = ctx.params.deviceId;
  const b = ctx.body ?? {};
  const messageId = b.message_id ?? b.id;
  if (messageId !== void 0 && messageId !== null) {
    const { changes: changes2 } = await d.execute(
      `UPDATE messages SET is_read = 1, status = 'read'
        WHERE id = ? AND device_id = ?`,
      [Number(messageId), deviceId]
    );
    if (changes2 === 0)
      return fail("\u6D88\u606F\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
    return ok(null, "\u5DF2\u6807\u8BB0\u4E3A\u5DF2\u8BFB");
  }
  const { changes } = await d.execute(
    `UPDATE messages SET is_read = 1, status = 'read' WHERE device_id = ? AND is_read = 0`,
    [deviceId]
  );
  return ok({ count: changes }, `\u5DF2\u6807\u8BB0 ${changes} \u6761\u4E3A\u5DF2\u8BFB`);
}
__name(markAsRead, "markAsRead");
async function deleteMessage(ctx) {
  const d = db3(ctx);
  const { deviceId, messageId } = ctx.params;
  const { changes } = await d.execute(
    `DELETE FROM messages WHERE id = ? AND device_id = ?`,
    [Number(messageId), deviceId]
  );
  if (changes === 0)
    return fail("\u6D88\u606F\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u6D88\u606F\u5DF2\u5220\u9664");
}
__name(deleteMessage, "deleteMessage");
async function syncMessages(ctx) {
  const d = db3(ctx);
  const deviceId = ctx.params.deviceId;
  const b = ctx.body ?? {};
  const displayed = Array.isArray(b.displayed_ids) ? b.displayed_ids : [];
  let updated = 0;
  for (const id of displayed) {
    const numId = Number(id);
    if (!Number.isFinite(numId))
      continue;
    const { changes } = await d.execute(
      `UPDATE messages SET status = 'displayed', is_read = 1, displayed_at = datetime('now')
        WHERE id = ? AND device_id = ?`,
      [numId, deviceId]
    );
    updated += changes;
  }
  const pending = await d.query(
    `SELECT id, title, content, priority, category, created_at
       FROM messages
      WHERE device_id = ? AND is_read = 0
      ORDER BY priority ASC, created_at DESC
      LIMIT 20`,
    [deviceId]
  );
  return ok({ synced: updated, messages: pending });
}
__name(syncMessages, "syncMessages");
var messageRoutes = [
  { method: "POST", pattern: "/api/message", handler: sendMessage, auth: "device" },
  { method: "GET", pattern: "/api/message/:deviceId", handler: getMessages, auth: "user" },
  { method: "GET", pattern: "/api/message/:deviceId/unread", handler: getUnreadMessages, auth: "device" },
  { method: "GET", pattern: "/api/message/:deviceId/pending", handler: getPendingMessages, auth: "device" },
  { method: "PUT", pattern: "/api/message/:deviceId/read", handler: markAsRead, auth: "device" },
  { method: "POST", pattern: "/api/message/:deviceId/sync", handler: syncMessages, auth: "device" },
  { method: "DELETE", pattern: "/api/message/:deviceId/:messageId", handler: deleteMessage, auth: "user" }
];

// src/controllers/firmware.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db4(ctx) {
  return createDb(ctx.env.DB);
}
__name(db4, "db");
function str4(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str4, "str");
async function addVersion(ctx) {
  const d = db4(ctx);
  const b = ctx.body ?? {};
  const version2 = str4(b.version);
  if (!version2)
    return fail("\u7F3A\u5C11 version", 400, "VALIDATION");
  const deviceModel = str4(b.device_model);
  const exists = await d.queryOne(
    `SELECT id FROM firmware_versions WHERE version = ? AND device_model IS ?`,
    [version2, deviceModel || null]
  );
  if (exists)
    return fail("\u8BE5\u7248\u672C\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const { lastRowId } = await d.execute(
    `INSERT INTO firmware_versions
       (version, device_model, file_path, file_size, file_hash, release_notes, is_active)
     VALUES (?, ?, ?, ?, ?, ?, 0)`,
    [
      version2,
      deviceModel || null,
      str4(b.file_path) || null,
      b.file_size ? Number(b.file_size) : null,
      str4(b.file_hash) || null,
      str4(b.release_notes) || null
    ]
  );
  return ok({ id: lastRowId }, "\u7248\u672C\u5DF2\u6DFB\u52A0", 201);
}
__name(addVersion, "addVersion");
async function getAllVersions(ctx) {
  const d = db4(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const model = str4(ctx.query.get("device_model"));
  const where = model ? "WHERE device_model = ?" : "";
  const params = model ? [model] : [];
  const { items, total } = await d.paginate(
    `SELECT * FROM firmware_versions ${where} ORDER BY id DESC`,
    params,
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getAllVersions, "getAllVersions");
async function getActiveVersion(ctx) {
  const d = db4(ctx);
  const model = ctx.params.model;
  const row = await d.queryOne(
    `SELECT * FROM firmware_versions
      WHERE is_active = 1 AND (device_model = ? OR device_model IS NULL)
      ORDER BY id DESC LIMIT 1`,
    [model]
  );
  if (!row)
    return fail("\u6CA1\u6709\u53EF\u7528\u7684\u56FA\u4EF6\u7248\u672C", 404, "NOT_FOUND");
  return ok(row);
}
__name(getActiveVersion, "getActiveVersion");
async function getVersion(ctx) {
  const d = db4(ctx);
  const row = await d.queryOne(`SELECT * FROM firmware_versions WHERE id = ?`, [Number(ctx.params.id)]);
  if (!row)
    return fail("\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getVersion, "getVersion");
async function updateVersion(ctx) {
  const d = db4(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const fields = [];
  const params = [];
  for (const [col, val] of [
    ["version", b.version],
    ["device_model", b.device_model],
    ["file_path", b.file_path],
    ["release_notes", b.release_notes]
  ]) {
    if (val !== void 0) {
      fields.push(`${col} = ?`);
      params.push(str4(val) || null);
    }
  }
  if (b.file_size !== void 0) {
    fields.push("file_size = ?");
    params.push(Number(b.file_size));
  }
  if (b.file_hash !== void 0) {
    fields.push("file_hash = ?");
    params.push(str4(b.file_hash) || null);
  }
  if (fields.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u5B57\u6BB5", 400, "VALIDATION");
  params.push(id);
  const { changes } = await d.execute(
    `UPDATE firmware_versions SET ${fields.join(", ")} WHERE id = ?`,
    params
  );
  if (changes === 0)
    return fail("\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u7248\u672C\u5DF2\u66F4\u65B0");
}
__name(updateVersion, "updateVersion");
async function publishVersion(ctx) {
  const d = db4(ctx);
  const id = Number(ctx.params.id);
  const ver = await d.queryOne(
    `SELECT device_model FROM firmware_versions WHERE id = ?`,
    [id]
  );
  if (!ver)
    return fail("\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  if (ver.device_model) {
    await d.execute(
      `UPDATE firmware_versions SET is_active = 0 WHERE device_model = ?`,
      [ver.device_model]
    );
  } else {
    await d.execute(`UPDATE firmware_versions SET is_active = 0 WHERE device_model IS NULL`);
  }
  await d.execute(`UPDATE firmware_versions SET is_active = 1 WHERE id = ?`, [id]);
  return ok(null, "\u7248\u672C\u5DF2\u53D1\u5E03");
}
__name(publishVersion, "publishVersion");
async function deployVersion(ctx) {
  const d = db4(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const ver = await d.queryOne(
    `SELECT id, device_model FROM firmware_versions WHERE id = ?`,
    [id]
  );
  if (!ver)
    return fail("\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  let devices;
  const explicit = Array.isArray(b.device_ids) ? b.device_ids.map(String) : null;
  if (explicit && explicit.length) {
    const placeholders = explicit.map(() => "?").join(",");
    devices = await d.query(
      `SELECT device_id FROM devices WHERE device_id IN (${placeholders})`,
      explicit
    );
  } else if (ver.device_model) {
    devices = await d.query(
      `SELECT device_id FROM devices WHERE hardware_model = ?`,
      [ver.device_model]
    );
  } else {
    devices = await d.query(`SELECT device_id FROM devices`);
  }
  const { lastRowId: taskId } = await d.execute(
    `INSERT INTO firmware_push_tasks (firmware_id, device_model, status, total_devices)
     VALUES (?, ?, 'pending', ?)`,
    [ver.id, ver.device_model, devices.length]
  );
  for (const dev of devices) {
    await d.execute(`INSERT INTO firmware_push_logs (task_id, device_id, status) VALUES (?, ?, 'pending')`, [
      taskId,
      dev.device_id
    ]);
  }
  return ok({ task_id: taskId, device_count: devices.length }, "\u90E8\u7F72\u4EFB\u52A1\u5DF2\u521B\u5EFA", 201);
}
__name(deployVersion, "deployVersion");
async function deleteVersion(ctx) {
  const d = db4(ctx);
  const id = Number(ctx.params.id);
  const ver = await d.queryOne(
    `SELECT is_active FROM firmware_versions WHERE id = ?`,
    [id]
  );
  if (!ver)
    return fail("\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  if (ver.is_active)
    return fail("\u4E0D\u80FD\u5220\u9664\u5DF2\u53D1\u5E03\u7684\u7248\u672C\uFF0C\u8BF7\u5148\u53D6\u6D88\u53D1\u5E03", 400, "VALIDATION");
  await d.execute(`DELETE FROM firmware_versions WHERE id = ?`, [id]);
  return ok(null, "\u7248\u672C\u5DF2\u5220\u9664");
}
__name(deleteVersion, "deleteVersion");
var firmwareRoutes = [
  { method: "POST", pattern: "/api/firmware", handler: addVersion, auth: "admin" },
  { method: "GET", pattern: "/api/firmware", handler: getAllVersions, auth: "user" },
  { method: "GET", pattern: "/api/firmware/active/:model", handler: getActiveVersion, auth: "device" },
  { method: "PUT", pattern: "/api/firmware/publish/:id", handler: publishVersion, auth: "admin" },
  { method: "POST", pattern: "/api/firmware/:id/deploy", handler: deployVersion, auth: "admin" },
  { method: "GET", pattern: "/api/firmware/:id", handler: getVersion, auth: "user" },
  { method: "PUT", pattern: "/api/firmware/:id", handler: updateVersion, auth: "admin" },
  { method: "DELETE", pattern: "/api/firmware/:id", handler: deleteVersion, auth: "admin" }
];

// src/controllers/group.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db5(ctx) {
  return createDb(ctx.env.DB);
}
__name(db5, "db");
function str5(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str5, "str");
async function createGroup(ctx) {
  const d = db5(ctx);
  const b = ctx.body ?? {};
  const name = str5(b.name);
  if (!name)
    return fail("\u7F3A\u5C11\u5206\u7EC4\u540D\u79F0", 400, "VALIDATION");
  const exists = await d.queryOne(`SELECT id FROM device_groups WHERE name = ?`, [name]);
  if (exists)
    return fail("\u5206\u7EC4\u540D\u79F0\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const { lastRowId } = await d.execute(
    `INSERT INTO device_groups (name, description, parent_id) VALUES (?, ?, ?)`,
    [name, str5(b.description) || null, b.parent_id ? Number(b.parent_id) : null]
  );
  return ok({ id: lastRowId }, "\u5206\u7EC4\u5DF2\u521B\u5EFA", 201);
}
__name(createGroup, "createGroup");
async function getGroups(ctx) {
  const d = db5(ctx);
  const rows = await d.query(
    `SELECT g.*,
            (SELECT COUNT(*) FROM device_group_devices gd WHERE gd.group_id = g.id) AS device_count
       FROM device_groups g ORDER BY g.id ASC`
  );
  return ok(rows);
}
__name(getGroups, "getGroups");
async function getGroupTree(ctx) {
  const d = db5(ctx);
  const rows = await d.query(`SELECT * FROM device_groups ORDER BY id ASC`);
  const map = /* @__PURE__ */ new Map();
  for (const r of rows) {
    map.set(r.id, { id: r.id, name: r.name, description: r.description, children: [] });
  }
  const roots = [];
  for (const r of rows) {
    const node = map.get(r.id);
    if (r.parent_id && map.has(r.parent_id)) {
      map.get(r.parent_id).children.push(node);
    } else {
      roots.push(node);
    }
  }
  return ok(roots);
}
__name(getGroupTree, "getGroupTree");
async function getGroup(ctx) {
  const d = db5(ctx);
  const id = Number(ctx.params.id);
  const row = await d.queryOne(`SELECT * FROM device_groups WHERE id = ?`, [id]);
  if (!row)
    return fail("\u5206\u7EC4\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getGroup, "getGroup");
async function getChildGroups(ctx) {
  const d = db5(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(`SELECT * FROM device_groups WHERE parent_id = ? ORDER BY id ASC`, [id]);
  return ok(rows);
}
__name(getChildGroups, "getChildGroups");
async function updateGroup(ctx) {
  const d = db5(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const fields = [];
  const params = [];
  if (b.name !== void 0) {
    fields.push("name = ?");
    params.push(str5(b.name));
  }
  if (b.description !== void 0) {
    fields.push("description = ?");
    params.push(str5(b.description) || null);
  }
  if (b.parent_id !== void 0) {
    if (Number(b.parent_id) === id)
      return fail("\u4E0D\u80FD\u5C06\u5206\u7EC4\u8BBE\u4E3A\u81EA\u5DF1\u7684\u7236\u8282\u70B9", 400, "VALIDATION");
    fields.push("parent_id = ?");
    params.push(b.parent_id ? Number(b.parent_id) : null);
  }
  if (fields.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u5B57\u6BB5", 400, "VALIDATION");
  params.push(id);
  const { changes } = await d.execute(`UPDATE device_groups SET ${fields.join(", ")} WHERE id = ?`, params);
  if (changes === 0)
    return fail("\u5206\u7EC4\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u5206\u7EC4\u5DF2\u66F4\u65B0");
}
__name(updateGroup, "updateGroup");
async function deleteGroup(ctx) {
  const d = db5(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM device_group_devices WHERE group_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM device_groups WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u5206\u7EC4\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u5206\u7EC4\u5DF2\u5220\u9664");
}
__name(deleteGroup, "deleteGroup");
async function addDeviceToGroup(ctx) {
  const d = db5(ctx);
  const b = ctx.body ?? {};
  const groupId = Number(b.group_id);
  const deviceId = str5(b.device_id);
  if (!groupId || !deviceId)
    return fail("\u7F3A\u5C11 group_id \u6216 device_id", 400, "VALIDATION");
  const exists = await d.queryOne(
    `SELECT id FROM device_group_devices WHERE group_id = ? AND device_id = ?`,
    [groupId, deviceId]
  );
  if (exists)
    return fail("\u8BBE\u5907\u5DF2\u5728\u8BE5\u5206\u7EC4\u4E2D", 409, "DUPLICATE");
  await d.execute(`INSERT INTO device_group_devices (group_id, device_id) VALUES (?, ?)`, [
    groupId,
    deviceId
  ]);
  return ok(null, "\u5DF2\u52A0\u5165\u5206\u7EC4", 201);
}
__name(addDeviceToGroup, "addDeviceToGroup");
async function removeDeviceFromGroup(ctx) {
  const d = db5(ctx);
  const b = ctx.body ?? {};
  const groupId = Number(b.group_id);
  const deviceId = str5(b.device_id);
  if (!groupId || !deviceId)
    return fail("\u7F3A\u5C11 group_id \u6216 device_id", 400, "VALIDATION");
  const { changes } = await d.execute(
    `DELETE FROM device_group_devices WHERE group_id = ? AND device_id = ?`,
    [groupId, deviceId]
  );
  if (changes === 0)
    return fail("\u8BBE\u5907\u4E0D\u5728\u8BE5\u5206\u7EC4\u4E2D", 404, "NOT_FOUND");
  return ok(null, "\u5DF2\u79FB\u51FA\u5206\u7EC4");
}
__name(removeDeviceFromGroup, "removeDeviceFromGroup");
async function getDevicesByGroup(ctx) {
  const d = db5(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(
    `SELECT d.* FROM device_group_devices gd
       JOIN devices d ON d.device_id = gd.device_id
      WHERE gd.group_id = ? ORDER BY d.id DESC`,
    [id]
  );
  return ok(rows);
}
__name(getDevicesByGroup, "getDevicesByGroup");
var groupRoutes = [
  { method: "POST", pattern: "/api/group", handler: createGroup, auth: "user" },
  { method: "GET", pattern: "/api/group", handler: getGroups, auth: "user" },
  { method: "GET", pattern: "/api/group/tree", handler: getGroupTree, auth: "user" },
  { method: "POST", pattern: "/api/group/add_device", handler: addDeviceToGroup, auth: "user" },
  { method: "POST", pattern: "/api/group/remove_device", handler: removeDeviceFromGroup, auth: "user" },
  { method: "GET", pattern: "/api/group/devices/:id", handler: getDevicesByGroup, auth: "user" },
  { method: "GET", pattern: "/api/group/:id/children", handler: getChildGroups, auth: "user" },
  { method: "GET", pattern: "/api/group/:id", handler: getGroup, auth: "user" },
  { method: "PUT", pattern: "/api/group/:id", handler: updateGroup, auth: "user" },
  { method: "DELETE", pattern: "/api/group/:id", handler: deleteGroup, auth: "user" }
];

// src/controllers/tag.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db6(ctx) {
  return createDb(ctx.env.DB);
}
__name(db6, "db");
function str6(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str6, "str");
async function createTag(ctx) {
  const d = db6(ctx);
  const b = ctx.body ?? {};
  const name = str6(b.name);
  if (!name)
    return fail("\u7F3A\u5C11\u6807\u7B7E\u540D\u79F0", 400, "VALIDATION");
  const exists = await d.queryOne(`SELECT id FROM device_tags WHERE name = ?`, [name]);
  if (exists)
    return fail("\u6807\u7B7E\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const { lastRowId } = await d.execute(
    `INSERT INTO device_tags (name, color, description) VALUES (?, ?, ?)`,
    [name, str6(b.color) || null, str6(b.description) || null]
  );
  return ok({ id: lastRowId }, "\u6807\u7B7E\u5DF2\u521B\u5EFA", 201);
}
__name(createTag, "createTag");
async function getTags(ctx) {
  const d = db6(ctx);
  const rows = await d.query(
    `SELECT t.*,
            (SELECT COUNT(*) FROM device_tag_relations r WHERE r.tag_id = t.id) AS device_count
       FROM device_tags t ORDER BY t.id ASC`
  );
  return ok(rows);
}
__name(getTags, "getTags");
async function getTag(ctx) {
  const d = db6(ctx);
  const row = await d.queryOne(`SELECT * FROM device_tags WHERE id = ?`, [Number(ctx.params.id)]);
  if (!row)
    return fail("\u6807\u7B7E\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getTag, "getTag");
async function updateTag(ctx) {
  const d = db6(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const fields = [];
  const params = [];
  if (b.name !== void 0) {
    fields.push("name = ?");
    params.push(str6(b.name));
  }
  if (b.color !== void 0) {
    fields.push("color = ?");
    params.push(str6(b.color) || null);
  }
  if (b.description !== void 0) {
    fields.push("description = ?");
    params.push(str6(b.description) || null);
  }
  if (fields.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u5B57\u6BB5", 400, "VALIDATION");
  params.push(id);
  const { changes } = await d.execute(`UPDATE device_tags SET ${fields.join(", ")} WHERE id = ?`, params);
  if (changes === 0)
    return fail("\u6807\u7B7E\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u6807\u7B7E\u5DF2\u66F4\u65B0");
}
__name(updateTag, "updateTag");
async function deleteTag(ctx) {
  const d = db6(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM device_tag_relations WHERE tag_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM device_tags WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u6807\u7B7E\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u6807\u7B7E\u5DF2\u5220\u9664");
}
__name(deleteTag, "deleteTag");
async function addTagToDevice(ctx) {
  const d = db6(ctx);
  const b = ctx.body ?? {};
  const tagId = Number(b.tag_id);
  const deviceId = str6(b.device_id);
  if (!tagId || !deviceId)
    return fail("\u7F3A\u5C11 tag_id \u6216 device_id", 400, "VALIDATION");
  const exists = await d.queryOne(
    `SELECT id FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
    [tagId, deviceId]
  );
  if (exists)
    return fail("\u8BBE\u5907\u5DF2\u6709\u8BE5\u6807\u7B7E", 409, "DUPLICATE");
  await d.execute(`INSERT INTO device_tag_relations (tag_id, device_id) VALUES (?, ?)`, [tagId, deviceId]);
  return ok(null, "\u6807\u7B7E\u5DF2\u6DFB\u52A0", 201);
}
__name(addTagToDevice, "addTagToDevice");
async function removeTagFromDevice(ctx) {
  const d = db6(ctx);
  const b = ctx.body ?? {};
  const tagId = Number(b.tag_id);
  const deviceId = str6(b.device_id);
  if (!tagId || !deviceId)
    return fail("\u7F3A\u5C11 tag_id \u6216 device_id", 400, "VALIDATION");
  const { changes } = await d.execute(
    `DELETE FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
    [tagId, deviceId]
  );
  if (changes === 0)
    return fail("\u672A\u627E\u5230\u5173\u8054", 404, "NOT_FOUND");
  return ok(null, "\u6807\u7B7E\u5DF2\u79FB\u9664");
}
__name(removeTagFromDevice, "removeTagFromDevice");
async function batchAddTags(ctx) {
  const d = db6(ctx);
  const b = ctx.body ?? {};
  const tagId = Number(b.tag_id);
  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  if (!tagId || deviceIds.length === 0)
    return fail("\u7F3A\u5C11 tag_id \u6216 device_ids", 400, "VALIDATION");
  let added = 0;
  for (const devId of deviceIds) {
    const exists = await d.queryOne(
      `SELECT id FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
      [tagId, devId]
    );
    if (!exists) {
      await d.execute(`INSERT INTO device_tag_relations (tag_id, device_id) VALUES (?, ?)`, [tagId, devId]);
      added++;
    }
  }
  return ok({ added, skipped: deviceIds.length - added }, "\u6279\u91CF\u6DFB\u52A0\u5B8C\u6210");
}
__name(batchAddTags, "batchAddTags");
async function batchRemoveTags(ctx) {
  const d = db6(ctx);
  const b = ctx.body ?? {};
  const tagId = Number(b.tag_id);
  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  if (!tagId || deviceIds.length === 0)
    return fail("\u7F3A\u5C11 tag_id \u6216 device_ids", 400, "VALIDATION");
  let removed = 0;
  for (const devId of deviceIds) {
    const { changes } = await d.execute(
      `DELETE FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
      [tagId, devId]
    );
    removed += changes;
  }
  return ok({ removed }, "\u6279\u91CF\u79FB\u9664\u5B8C\u6210");
}
__name(batchRemoveTags, "batchRemoveTags");
async function getDevicesByTag(ctx) {
  const d = db6(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(
    `SELECT d.* FROM device_tag_relations r
       JOIN devices d ON d.device_id = r.device_id
      WHERE r.tag_id = ? ORDER BY d.id DESC`,
    [id]
  );
  return ok(rows);
}
__name(getDevicesByTag, "getDevicesByTag");
async function getTagsByDevice(ctx) {
  const d = db6(ctx);
  const deviceId = ctx.params.deviceId;
  const rows = await d.query(
    `SELECT t.* FROM device_tag_relations r
       JOIN device_tags t ON t.id = r.tag_id
      WHERE r.device_id = ? ORDER BY t.id ASC`,
    [deviceId]
  );
  return ok(rows);
}
__name(getTagsByDevice, "getTagsByDevice");
var tagRoutes = [
  { method: "POST", pattern: "/api/tag", handler: createTag, auth: "user" },
  { method: "GET", pattern: "/api/tag", handler: getTags, auth: "user" },
  { method: "POST", pattern: "/api/tag/add_device", handler: addTagToDevice, auth: "user" },
  { method: "POST", pattern: "/api/tag/remove_device", handler: removeTagFromDevice, auth: "user" },
  { method: "POST", pattern: "/api/tag/batch_add", handler: batchAddTags, auth: "user" },
  { method: "POST", pattern: "/api/tag/batch_remove", handler: batchRemoveTags, auth: "user" },
  { method: "GET", pattern: "/api/tag/devices/:id", handler: getDevicesByTag, auth: "user" },
  { method: "GET", pattern: "/api/tag/device_tags/:deviceId", handler: getTagsByDevice, auth: "user" },
  { method: "GET", pattern: "/api/tag/:id", handler: getTag, auth: "user" },
  { method: "PUT", pattern: "/api/tag/:id", handler: updateTag, auth: "user" },
  { method: "DELETE", pattern: "/api/tag/:id", handler: deleteTag, auth: "user" }
];

// src/controllers/notification.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db7(ctx) {
  return createDb(ctx.env.DB);
}
__name(db7, "db");
function str7(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str7, "str");
function userId(ctx) {
  return ctx.user?.id ?? 0;
}
__name(userId, "userId");
async function getNotifications(ctx) {
  const d = db7(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const onlyUnread = ctx.query.get("unread") === "1";
  const uid = userId(ctx);
  const conds = ["(user_id IS NULL OR user_id = ?)"];
  const params = [uid];
  if (onlyUnread)
    conds.push("is_read = 0");
  const { items, total } = await d.paginate(
    `SELECT * FROM notifications WHERE ${conds.join(" AND ")} ORDER BY id DESC`,
    params,
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getNotifications, "getNotifications");
async function getUnreadCount(ctx) {
  const d = db7(ctx);
  const uid = userId(ctx);
  const n = await d.scalar(
    `SELECT COUNT(*) FROM notifications WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`,
    [uid]
  ) ?? 0;
  return ok({ unread: n });
}
__name(getUnreadCount, "getUnreadCount");
async function getNotificationStats(ctx) {
  const d = db7(ctx);
  const uid = userId(ctx);
  const total = await d.scalar(
    `SELECT COUNT(*) FROM notifications WHERE user_id IS NULL OR user_id = ?`,
    [uid]
  ) ?? 0;
  const unread = await d.scalar(
    `SELECT COUNT(*) FROM notifications WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`,
    [uid]
  ) ?? 0;
  return ok({ total, unread, read: total - unread });
}
__name(getNotificationStats, "getNotificationStats");
async function markAllAsRead(ctx) {
  const d = db7(ctx);
  const uid = userId(ctx);
  const { changes } = await d.execute(
    `UPDATE notifications SET is_read = 1 WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`,
    [uid]
  );
  return ok({ count: changes }, `\u5DF2\u6807\u8BB0 ${changes} \u6761\u4E3A\u5DF2\u8BFB`);
}
__name(markAllAsRead, "markAllAsRead");
async function getNotification(ctx) {
  const d = db7(ctx);
  const row = await d.queryOne(`SELECT * FROM notifications WHERE id = ?`, [Number(ctx.params.id)]);
  if (!row)
    return fail("\u901A\u77E5\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getNotification, "getNotification");
async function publishNotification(ctx) {
  const d = db7(ctx);
  const b = ctx.body ?? {};
  const title2 = str7(b.title);
  if (!title2)
    return fail("\u7F3A\u5C11\u6807\u9898", 400, "VALIDATION");
  const targetUser = b.user_id !== void 0 && b.user_id !== null ? Number(b.user_id) : null;
  const { lastRowId } = await d.execute(
    `INSERT INTO notifications (user_id, title, content, type) VALUES (?, ?, ?, ?)`,
    [targetUser, title2, str7(b.content), str7(b.type) || "system"]
  );
  return ok({ id: lastRowId }, "\u901A\u77E5\u5DF2\u53D1\u5E03", 201);
}
__name(publishNotification, "publishNotification");
async function markAsRead2(ctx) {
  const d = db7(ctx);
  const id = Number(ctx.params.id);
  const { changes } = await d.execute(`UPDATE notifications SET is_read = 1 WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u901A\u77E5\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u5DF2\u6807\u8BB0\u4E3A\u5DF2\u8BFB");
}
__name(markAsRead2, "markAsRead");
async function deleteNotification(ctx) {
  const d = db7(ctx);
  const id = Number(ctx.params.id);
  const { changes } = await d.execute(`DELETE FROM notifications WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u901A\u77E5\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u901A\u77E5\u5DF2\u5220\u9664");
}
__name(deleteNotification, "deleteNotification");
var notificationRoutes = [
  { method: "GET", pattern: "/api/notification", handler: getNotifications, auth: "user" },
  { method: "GET", pattern: "/api/notification/unread-count", handler: getUnreadCount, auth: "user" },
  { method: "GET", pattern: "/api/notification/stats", handler: getNotificationStats, auth: "user" },
  { method: "PUT", pattern: "/api/notification/read-all", handler: markAllAsRead, auth: "user" },
  { method: "POST", pattern: "/api/notification/all-read", handler: markAllAsRead, auth: "user" },
  { method: "PUT", pattern: "/api/notification", handler: markAllAsRead, auth: "user" },
  { method: "POST", pattern: "/api/notification/publish", handler: publishNotification, auth: "admin" },
  { method: "PUT", pattern: "/api/notification/:id/read", handler: markAsRead2, auth: "user" },
  { method: "GET", pattern: "/api/notification/:id", handler: getNotification, auth: "user" },
  { method: "PUT", pattern: "/api/notification/:id", handler: markAsRead2, auth: "user" },
  { method: "DELETE", pattern: "/api/notification/:id", handler: deleteNotification, auth: "user" }
];

// src/controllers/plugin.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db8(ctx) {
  return createDb(ctx.env.DB);
}
__name(db8, "db");
function str8(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str8, "str");
var BUILTIN_PLUGINS = [
  { name: "clock", version: "1.0.0", description: "\u65F6\u949F\u663E\u793A", author: "InkClock", type: "native", entry: "builtin://clock" },
  { name: "weather", version: "1.0.0", description: "\u5929\u6C14\u663E\u793A", author: "InkClock", type: "native", entry: "builtin://weather" },
  { name: "calendar", version: "1.0.0", description: "\u65E5\u5386\u663E\u793A", author: "InkClock", type: "native", entry: "builtin://calendar" },
  { name: "stock", version: "1.0.0", description: "\u80A1\u7968\u884C\u60C5", author: "InkClock", type: "native", entry: "builtin://stock" },
  { name: "message", version: "1.0.0", description: "\u6D88\u606F\u63A8\u9001", author: "InkClock", type: "native", entry: "builtin://message" }
];
async function getPlugins(ctx) {
  const d = db8(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const { items, total } = await d.paginate(
    `SELECT * FROM plugins ORDER BY id ASC`,
    [],
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getPlugins, "getPlugins");
async function getPluginStats(ctx) {
  const d = db8(ctx);
  const total = await d.scalar(`SELECT COUNT(*) FROM plugins`) ?? 0;
  const enabled = await d.scalar(`SELECT COUNT(*) FROM plugins WHERE status = 'enabled'`) ?? 0;
  const pending = await d.scalar(`SELECT COUNT(*) FROM plugins WHERE status = 'pending'`) ?? 0;
  return ok({ total, enabled, pending, disabled: total - enabled - pending });
}
__name(getPluginStats, "getPluginStats");
async function getDevicePlugins(ctx) {
  const d = db8(ctx);
  const deviceId = ctx.params.deviceId;
  const rows = await d.query(
    `SELECT p.*, dp.enabled AS device_enabled, dp.config AS device_config
       FROM device_plugins dp JOIN plugins p ON p.id = dp.plugin_id
      WHERE dp.device_id = ? ORDER BY p.id ASC`,
    [deviceId]
  );
  return ok(rows);
}
__name(getDevicePlugins, "getDevicePlugins");
async function getPendingPlugins(ctx) {
  const d = db8(ctx);
  const rows = await d.query(`SELECT * FROM plugins WHERE status = 'pending' ORDER BY id DESC`);
  return ok(rows);
}
__name(getPendingPlugins, "getPendingPlugins");
async function addExternalPlugin(ctx) {
  const d = db8(ctx);
  const b = ctx.body ?? {};
  const name = str8(b.name);
  const url = str8(b.url) || str8(b.entry);
  if (!name)
    return fail("\u7F3A\u5C11\u63D2\u4EF6\u540D\u79F0", 400, "VALIDATION");
  if (!url)
    return fail("\u7F3A\u5C11\u63D2\u4EF6\u5730\u5740", 400, "VALIDATION");
  const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [name]);
  if (exists)
    return fail("\u63D2\u4EF6\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const { lastRowId } = await d.execute(
    `INSERT INTO plugins (name, version, description, author, type, entry, status, config)
     VALUES (?, ?, ?, ?, 'external', ?, 'pending', ?)`,
    [
      name,
      str8(b.version) || "1.0.0",
      str8(b.description) || null,
      str8(b.author) || null,
      url,
      b.config ? JSON.stringify(b.config) : null
    ]
  );
  return ok({ id: lastRowId }, "\u63D2\u4EF6\u5DF2\u767B\u8BB0\uFF0C\u5F85\u5BA1\u6838", 201);
}
__name(addExternalPlugin, "addExternalPlugin");
async function uploadPlugin(ctx) {
  const b = ctx.body ?? {};
  const name = str8(b.name);
  if (!name)
    return fail("\u7F3A\u5C11\u63D2\u4EF6\u540D\u79F0", 400, "VALIDATION");
  const d = db8(ctx);
  const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [name]);
  if (exists)
    return fail("\u63D2\u4EF6\u5DF2\u5B58\u5728", 409, "DUPLICATE");
  const { lastRowId } = await d.execute(
    `INSERT INTO plugins (name, version, description, author, type, entry, status)
     VALUES (?, ?, ?, ?, 'uploaded', ?, 'pending')`,
    [
      name,
      str8(b.version) || "1.0.0",
      str8(b.description) || null,
      str8(b.author) || null,
      str8(b.filename) || name
    ]
  );
  return ok({ id: lastRowId }, "\u63D2\u4EF6\u5DF2\u4E0A\u4F20\uFF0C\u5F85\u5BA1\u6838", 201);
}
__name(uploadPlugin, "uploadPlugin");
async function initializePlugins(ctx) {
  const d = db8(ctx);
  let created = 0;
  for (const p of BUILTIN_PLUGINS) {
    const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [p.name]);
    if (!exists) {
      await d.execute(
        `INSERT INTO plugins (name, version, description, author, type, entry, status, is_builtin)
         VALUES (?, ?, ?, ?, ?, ?, 'enabled', 1)`,
        [p.name, p.version, p.description, p.author, p.type, p.entry]
      );
      created++;
    }
  }
  return ok({ created, total: BUILTIN_PLUGINS.length }, `\u5DF2\u521D\u59CB\u5316 ${created} \u4E2A\u5185\u7F6E\u63D2\u4EF6`);
}
__name(initializePlugins, "initializePlugins");
async function getPlugin(ctx) {
  const d = db8(ctx);
  const row = await d.queryOne(`SELECT * FROM plugins WHERE id = ?`, [Number(ctx.params.id)]);
  if (!row)
    return fail("\u63D2\u4EF6\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(row);
}
__name(getPlugin, "getPlugin");
async function togglePlugin(ctx) {
  const d = db8(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const current = await d.queryOne(`SELECT status FROM plugins WHERE id = ?`, [id]);
  if (!current)
    return fail("\u63D2\u4EF6\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const next = b.status !== void 0 ? str8(b.status) : current.status === "enabled" ? "disabled" : "enabled";
  await d.execute(`UPDATE plugins SET status = ?, updated_at = datetime('now') WHERE id = ?`, [next, id]);
  return ok({ status: next }, "\u63D2\u4EF6\u72B6\u6001\u5DF2\u66F4\u65B0");
}
__name(togglePlugin, "togglePlugin");
async function approvePlugin(ctx) {
  const d = db8(ctx);
  const id = Number(ctx.params.id);
  const { changes } = await d.execute(
    `UPDATE plugins SET status = 'enabled', updated_at = datetime('now') WHERE id = ?`,
    [id]
  );
  if (changes === 0)
    return fail("\u63D2\u4EF6\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u63D2\u4EF6\u5DF2\u5BA1\u6838\u901A\u8FC7");
}
__name(approvePlugin, "approvePlugin");
async function enablePluginForDevice(ctx) {
  const d = db8(ctx);
  const { deviceId, pluginId } = ctx.params;
  const exists = await d.queryOne(
    `SELECT id FROM device_plugins WHERE device_id = ? AND plugin_id = ?`,
    [deviceId, Number(pluginId)]
  );
  if (exists) {
    await d.execute(`UPDATE device_plugins SET enabled = 1 WHERE device_id = ? AND plugin_id = ?`, [
      deviceId,
      Number(pluginId)
    ]);
  } else {
    await d.execute(`INSERT INTO device_plugins (device_id, plugin_id, enabled) VALUES (?, ?, 1)`, [
      deviceId,
      Number(pluginId)
    ]);
  }
  return ok(null, "\u5DF2\u4E3A\u8BBE\u5907\u542F\u7528\u63D2\u4EF6");
}
__name(enablePluginForDevice, "enablePluginForDevice");
async function disablePluginForDevice(ctx) {
  const d = db8(ctx);
  const { deviceId, pluginId } = ctx.params;
  const { changes } = await d.execute(
    `UPDATE device_plugins SET enabled = 0 WHERE device_id = ? AND plugin_id = ?`,
    [deviceId, Number(pluginId)]
  );
  if (changes === 0)
    return fail("\u672A\u627E\u5230\u8BBE\u5907\u63D2\u4EF6\u914D\u7F6E", 404, "NOT_FOUND");
  return ok(null, "\u5DF2\u4E3A\u8BBE\u5907\u7981\u7528\u63D2\u4EF6");
}
__name(disablePluginForDevice, "disablePluginForDevice");
async function deletePlugin(ctx) {
  const d = db8(ctx);
  const id = Number(ctx.params.id);
  const p = await d.queryOne(`SELECT is_builtin FROM plugins WHERE id = ?`, [id]);
  if (!p)
    return fail("\u63D2\u4EF6\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  if (p.is_builtin)
    return fail("\u5185\u7F6E\u63D2\u4EF6\u4E0D\u80FD\u5220\u9664", 400, "VALIDATION");
  await d.execute(`DELETE FROM device_plugins WHERE plugin_id = ?`, [id]);
  await d.execute(`DELETE FROM plugins WHERE id = ?`, [id]);
  return ok(null, "\u63D2\u4EF6\u5DF2\u5220\u9664");
}
__name(deletePlugin, "deletePlugin");
var pluginRoutes = [
  { method: "GET", pattern: "/api/plugin", handler: getPlugins, auth: "user" },
  { method: "GET", pattern: "/api/plugin/stats", handler: getPluginStats, auth: "user" },
  { method: "GET", pattern: "/api/plugin/pending", handler: getPendingPlugins, auth: "admin" },
  { method: "POST", pattern: "/api/plugin/external", handler: addExternalPlugin, auth: "admin" },
  { method: "POST", pattern: "/api/plugin/upload", handler: uploadPlugin, auth: "admin" },
  { method: "POST", pattern: "/api/plugin/initialize", handler: initializePlugins, auth: "admin" },
  { method: "POST", pattern: "/api/plugin/init", handler: initializePlugins, auth: "admin" },
  { method: "GET", pattern: "/api/plugin/device/:deviceId", handler: getDevicePlugins, auth: "user" },
  {
    method: "POST",
    pattern: "/api/plugin/device/:deviceId/enable/:pluginId",
    handler: enablePluginForDevice,
    auth: "admin"
  },
  {
    method: "POST",
    pattern: "/api/plugin/device/:deviceId/disable/:pluginId",
    handler: disablePluginForDevice,
    auth: "admin"
  },
  { method: "POST", pattern: "/api/plugin/approve/:id", handler: approvePlugin, auth: "admin" },
  { method: "PUT", pattern: "/api/plugin/:id/toggle", handler: togglePlugin, auth: "admin" },
  { method: "GET", pattern: "/api/plugin/:id", handler: getPlugin, auth: "user" },
  { method: "DELETE", pattern: "/api/plugin/:id", handler: deletePlugin, auth: "admin" }
];

// src/controllers/pushTask.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db9(ctx) {
  return createDb(ctx.env.DB);
}
__name(db9, "db");
function str9(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str9, "str");
async function createPushTask(ctx) {
  const d = db9(ctx);
  const b = ctx.body ?? {};
  const firmwareId = Number(b.firmware_id);
  if (!firmwareId)
    return fail("\u7F3A\u5C11 firmware_id", 400, "VALIDATION");
  const fw = await d.queryOne(
    `SELECT device_model FROM firmware_versions WHERE id = ?`,
    [firmwareId]
  );
  if (!fw)
    return fail("\u56FA\u4EF6\u7248\u672C\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  const { lastRowId } = await d.execute(
    `INSERT INTO firmware_push_tasks (firmware_id, device_model, status, total_devices)
     VALUES (?, ?, 'pending', ?)`,
    [firmwareId, fw.device_model, deviceIds.length]
  );
  for (const devId of deviceIds) {
    await d.execute(`INSERT INTO firmware_push_logs (task_id, device_id, status) VALUES (?, ?, 'pending')`, [
      lastRowId,
      devId
    ]);
  }
  return ok({ id: lastRowId }, "\u63A8\u9001\u4EFB\u52A1\u5DF2\u521B\u5EFA", 201);
}
__name(createPushTask, "createPushTask");
async function getPushTasks(ctx) {
  const d = db9(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const { items, total } = await d.paginate(
    `SELECT t.*, f.version AS firmware_version
       FROM firmware_push_tasks t
       LEFT JOIN firmware_versions f ON f.id = t.firmware_id
      ORDER BY t.id DESC`,
    [],
    page,
    pageSize
  );
  return paginated(items, total, page, pageSize);
}
__name(getPushTasks, "getPushTasks");
async function getPushTask(ctx) {
  const d = db9(ctx);
  const id = Number(ctx.params.id);
  const task = await d.queryOne(`SELECT * FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (!task)
    return fail("\u4EFB\u52A1\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  const logs = await d.query(`SELECT * FROM firmware_push_logs WHERE task_id = ? ORDER BY id ASC`, [id]);
  return ok({ ...task, logs });
}
__name(getPushTask, "getPushTask");
async function updatePushTaskStatus(ctx) {
  const d = db9(ctx);
  const id = Number(ctx.params.id);
  const b = ctx.body ?? {};
  const status2 = str9(b.status);
  if (!status2)
    return fail("\u7F3A\u5C11 status", 400, "VALIDATION");
  const { changes } = await d.execute(
    `UPDATE firmware_push_tasks SET status = ?, updated_at = datetime('now') WHERE id = ?`,
    [status2, id]
  );
  if (changes === 0)
    return fail("\u4EFB\u52A1\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u4EFB\u52A1\u72B6\u6001\u5DF2\u66F4\u65B0");
}
__name(updatePushTaskStatus, "updatePushTaskStatus");
async function deletePushTask(ctx) {
  const d = db9(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM firmware_push_logs WHERE task_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (changes === 0)
    return fail("\u4EFB\u52A1\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok(null, "\u4EFB\u52A1\u5DF2\u5220\u9664");
}
__name(deletePushTask, "deletePushTask");
async function addPushLog(ctx) {
  const d = db9(ctx);
  const b = ctx.body ?? {};
  const taskId = Number(b.task_id);
  const deviceId = str9(b.device_id);
  if (!taskId || !deviceId)
    return fail("\u7F3A\u5C11 task_id \u6216 device_id", 400, "VALIDATION");
  const status2 = str9(b.status) || "pending";
  await d.execute(
    `INSERT INTO firmware_push_logs (task_id, device_id, status, message) VALUES (?, ?, ?, ?)`,
    [taskId, deviceId, status2, str9(b.message) || null]
  );
  const success = await d.scalar(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'success'`,
    [taskId]
  ) ?? 0;
  const failCount = await d.scalar(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'failed'`,
    [taskId]
  ) ?? 0;
  await d.execute(
    `UPDATE firmware_push_tasks SET success_count = ?, fail_count = ?, updated_at = datetime('now')
      WHERE id = ?`,
    [success, failCount, taskId]
  );
  return ok(null, "\u65E5\u5FD7\u5DF2\u6DFB\u52A0", 201);
}
__name(addPushLog, "addPushLog");
async function batchAddPushLogs(ctx) {
  const d = db9(ctx);
  const b = ctx.body ?? {};
  const taskId = Number(b.task_id);
  const logs = Array.isArray(b.logs) ? b.logs : [];
  if (!taskId || logs.length === 0)
    return fail("\u7F3A\u5C11 task_id \u6216 logs", 400, "VALIDATION");
  for (const lg of logs) {
    await d.execute(
      `INSERT INTO firmware_push_logs (task_id, device_id, status, message) VALUES (?, ?, ?, ?)`,
      [taskId, str9(lg.device_id), str9(lg.status) || "pending", str9(lg.message) || null]
    );
  }
  const success = await d.scalar(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'success'`,
    [taskId]
  ) ?? 0;
  const failCount = await d.scalar(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'failed'`,
    [taskId]
  ) ?? 0;
  await d.execute(
    `UPDATE firmware_push_tasks SET success_count = ?, fail_count = ?, updated_at = datetime('now')
      WHERE id = ?`,
    [success, failCount, taskId]
  );
  return ok({ added: logs.length }, "\u6279\u91CF\u65E5\u5FD7\u5DF2\u6DFB\u52A0", 201);
}
__name(batchAddPushLogs, "batchAddPushLogs");
var pushTaskRoutes = [
  { method: "POST", pattern: "/api/push_task", handler: createPushTask, auth: "admin" },
  { method: "GET", pattern: "/api/push_task", handler: getPushTasks, auth: "user" },
  { method: "POST", pattern: "/api/push_task/add_log", handler: addPushLog, auth: "device" },
  { method: "POST", pattern: "/api/push_task/batch_log", handler: batchAddPushLogs, auth: "device" },
  { method: "GET", pattern: "/api/push_task/:id", handler: getPushTask, auth: "user" },
  { method: "PUT", pattern: "/api/push_task/:id", handler: updatePushTaskStatus, auth: "admin" },
  { method: "DELETE", pattern: "/api/push_task/:id", handler: deletePushTask, auth: "admin" }
];

// src/controllers/system.ts
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_process();
init_virtual_unenv_global_polyfill_cloudflare_unenv_preset_node_console();
init_performance2();
init_db();
function db10(ctx) {
  return createDb(ctx.env.DB);
}
__name(db10, "db");
function str10(v, fallback = "") {
  return v === void 0 || v === null ? fallback : String(v).trim();
}
__name(str10, "str");
async function health(ctx) {
  const d = db10(ctx);
  let dbOk = true;
  try {
    await d.scalar(`SELECT 1`);
  } catch {
    dbOk = false;
  }
  return ok(
    {
      status: dbOk ? "healthy" : "degraded",
      service: "inkclock-worker",
      env: ctx.env.API_ENV ?? "unknown",
      database: dbOk ? "ok" : "error",
      timestamp: Math.floor(Date.now() / 1e3),
      uptime_note: "Cloudflare Worker \u65E0\u8FDB\u7A0B\u6982\u5FF5\uFF0C\u6B64\u5904\u4E3A\u8BF7\u6C42\u65F6\u523B"
    },
    dbOk ? "ok" : "degraded",
    dbOk ? 200 : 503
  );
}
__name(health, "health");
async function status(ctx) {
  const d = db10(ctx);
  const devices = await d.scalar(`SELECT COUNT(*) FROM devices`) ?? 0;
  const messages = await d.scalar(`SELECT COUNT(*) FROM messages`) ?? 0;
  const users = await d.scalar(`SELECT COUNT(*) FROM users`) ?? 0;
  const online = await d.scalar(`SELECT COUNT(*) FROM devices WHERE status = 1`) ?? 0;
  return ok({ devices, online, messages, users, version: "1.0.0" });
}
__name(status, "status");
async function getSystemSettings(ctx) {
  const d = db10(ctx);
  const rows = await d.query(
    `SELECT key_name, value FROM user_settings WHERE user_id = 0`
  );
  const settings = {};
  for (const r of rows)
    settings[r.key_name] = r.value;
  return ok(settings);
}
__name(getSystemSettings, "getSystemSettings");
async function updateSystemSettings(ctx) {
  const d = db10(ctx);
  const b = ctx.body ?? {};
  const entries = Object.entries(b).filter(([k]) => !["id", "user_id"].includes(k));
  if (entries.length === 0)
    return fail("\u6CA1\u6709\u8981\u66F4\u65B0\u7684\u8BBE\u7F6E\u9879", 400, "VALIDATION");
  for (const [k, v] of entries) {
    await d.execute(
      `INSERT INTO user_settings (user_id, key_name, value) VALUES (0, ?, ?)
       ON CONFLICT(user_id, key_name) DO UPDATE SET value = excluded.value, updated_at = datetime('now')`,
      [k, String(v ?? "")]
    );
  }
  return ok(null, "\u7CFB\u7EDF\u8BBE\u7F6E\u5DF2\u4FDD\u5B58");
}
__name(updateSystemSettings, "updateSystemSettings");
async function resetSystemSettings(ctx) {
  const d = db10(ctx);
  await d.execute(`DELETE FROM user_settings WHERE user_id = 0`);
  return ok(null, "\u7CFB\u7EDF\u8BBE\u7F6E\u5DF2\u91CD\u7F6E");
}
__name(resetSystemSettings, "resetSystemSettings");
async function getSystemInfo(ctx) {
  const d = db10(ctx);
  const tables = ["users", "devices", "messages", "firmware_versions", "plugins", "system_logs"];
  const counts = {};
  for (const t of tables) {
    try {
      counts[t] = await d.scalar(`SELECT COUNT(*) FROM ${t}`) ?? 0;
    } catch {
      counts[t] = -1;
    }
  }
  return ok({
    runtime: "Cloudflare Workers",
    database: "Cloudflare D1 (SQLite)",
    env: ctx.env.API_ENV ?? "unknown",
    counts
  });
}
__name(getSystemInfo, "getSystemInfo");
async function backupDatabase(ctx) {
  const d = db10(ctx);
  const users = await d.query(`SELECT id, username, email, is_admin, status, created_at FROM users`);
  const devices = await d.query(`SELECT * FROM devices`);
  return ok(
    {
      note: "\u5B8C\u6574\u5907\u4EFD\u8BF7\u4F7F\u7528 wrangler d1 export\u3002\u6B64\u5904\u8FD4\u56DE\u7528\u6237\u4E0E\u8BBE\u5907\u7684\u903B\u8F91\u5FEB\u7167\u3002",
      exported_at: (/* @__PURE__ */ new Date()).toISOString(),
      data: { users, devices }
    },
    "\u5907\u4EFD\u5FEB\u7167\u5DF2\u751F\u6210"
  );
}
__name(backupDatabase, "backupDatabase");
async function restartSystem(ctx) {
  const d = db10(ctx);
  await d.log("warn", "\u6536\u5230\u7CFB\u7EDF\u91CD\u542F\u8BF7\u6C42\uFF08Worker \u73AF\u5883\u65E0\u5B9E\u9645\u64CD\u4F5C\uFF09", null, ctx.user?.id);
  return ok(null, "\u8BF7\u6C42\u5DF2\u8BB0\u5F55\u3002Cloudflare Worker \u4E3A\u65E0\u72B6\u6001\u8FD0\u884C\uFF0C\u65E0\u9700\u91CD\u542F\u3002");
}
__name(restartSystem, "restartSystem");
async function clearCache(ctx) {
  const d = db10(ctx);
  const { changes: logChanges } = await d.execute(
    `DELETE FROM system_logs WHERE created_at < datetime('now', '-30 days')`
  );
  const { changes: taskChanges } = await d.execute(
    `DELETE FROM firmware_push_tasks WHERE status = 'completed' AND updated_at < datetime('now', '-30 days')`
  );
  return ok({ logs_cleared: logChanges, tasks_cleared: taskChanges }, "\u7F13\u5B58\u5DF2\u6E05\u7406");
}
__name(clearCache, "clearCache");
async function getAllConfig(ctx) {
  const d = db10(ctx);
  const rows = await d.query(
    `SELECT key_name, value FROM user_settings WHERE user_id = 0`
  );
  const config2 = {};
  for (const r of rows)
    config2[r.key_name] = r.value;
  return ok(config2);
}
__name(getAllConfig, "getAllConfig");
async function updateConfig(ctx) {
  return updateSystemSettings(ctx);
}
__name(updateConfig, "updateConfig");
async function getConfig(ctx) {
  const d = db10(ctx);
  const key = ctx.params.key;
  const row = await d.queryOne(
    `SELECT value FROM user_settings WHERE user_id = 0 AND key_name = ?`,
    [key]
  );
  if (!row)
    return fail("\u914D\u7F6E\u9879\u4E0D\u5B58\u5728", 404, "NOT_FOUND");
  return ok({ key, value: row.value });
}
__name(getConfig, "getConfig");
async function getSystemStatus(ctx) {
  const d = db10(ctx);
  const devices = await d.scalar(`SELECT COUNT(*) FROM devices`) ?? 0;
  const online = await d.scalar(`SELECT COUNT(*) FROM devices WHERE status = 1`) ?? 0;
  const messages = await d.scalar(`SELECT COUNT(*) FROM messages`) ?? 0;
  const pendingMsgs = await d.scalar(
    `SELECT COUNT(*) FROM messages WHERE status IN ('pending','scheduled')`
  ) ?? 0;
  return ok({
    devices_total: devices,
    devices_online: online,
    messages_total: messages,
    messages_pending: pendingMsgs
  });
}
__name(getSystemStatus, "getSystemStatus");
async function getApiMetrics(ctx) {
  const d = db10(ctx);
  const today = await d.scalar(
    `SELECT COUNT(*) FROM system_logs WHERE date(created_at) = date('now')`
  ) ?? 0;
  const errors = await d.scalar(
    `SELECT COUNT(*) FROM system_logs WHERE level = 'error' AND date(created_at) = date('now')`
  ) ?? 0;
  return ok({ requests_today: today, errors_today: errors });
}
__name(getApiMetrics, "getApiMetrics");
async function getLogAnalysis(ctx) {
  const d = db10(ctx);
  const limit = Math.min(Number(ctx.query.get("limit") ?? 100), 500);
  const level = str10(ctx.query.get("level"));
  const where = level ? "WHERE level = ?" : "";
  const params = level ? [level] : [];
  const rows = await d.query(
    `SELECT id, level, message, created_at FROM system_logs ${where}
      ORDER BY id DESC LIMIT ?`,
    [...params, limit]
  );
  const counts = await d.query(
    `SELECT level, COUNT(*) AS n FROM system_logs GROUP BY level`
  );
  return ok({ logs: rows, summary: counts });
}
__name(getLogAnalysis, "getLogAnalysis");
async function gateway(ctx) {
  const path = ctx.params.wildcard ?? "";
  return fail(
    `\u672A\u5B9E\u73B0\u7684\u7F51\u5173\u63A5\u53E3\uFF1A${ctx.req.method} /api/gateway/${path}`,
    404,
    "NOT_IMPLEMENTED"
  );
}
__name(gateway, "gateway");
var systemRoutes = [
  // Health / Status（公开）
  { method: "GET", pattern: "/health", handler: health, auth: "none" },
  { method: "GET", pattern: "/api/health", handler: health, auth: "none" },
  { method: "GET", pattern: "/api/status", handler: status, auth: "none" },
  // System
  { method: "GET", pattern: "/api/system/settings", handler: getSystemSettings, auth: "admin" },
  { method: "PUT", pattern: "/api/system/settings", handler: updateSystemSettings, auth: "admin" },
  { method: "POST", pattern: "/api/system/settings/reset", handler: resetSystemSettings, auth: "admin" },
  { method: "GET", pattern: "/api/system/info", handler: getSystemInfo, auth: "admin" },
  { method: "GET", pattern: "/api/system/database/backup", handler: backupDatabase, auth: "admin" },
  { method: "POST", pattern: "/api/system/restart", handler: restartSystem, auth: "admin" },
  { method: "POST", pattern: "/api/system/cache/clear", handler: clearCache, auth: "admin" },
  // Config
  { method: "GET", pattern: "/api/config", handler: getAllConfig, auth: "admin" },
  { method: "PUT", pattern: "/api/config", handler: updateConfig, auth: "admin" },
  { method: "GET", pattern: "/api/config/:key", handler: getConfig, auth: "admin" },
  // Monitoring
  { method: "GET", pattern: "/api/monitoring/status", handler: getSystemStatus, auth: "admin" },
  { method: "GET", pattern: "/api/monitoring/metrics", handler: getApiMetrics, auth: "admin" },
  { method: "GET", pattern: "/api/monitoring/logs", handler: getLogAnalysis, auth: "admin" },
  // Gateway（必须最后注册，避免吞并具体路由）
  { method: "GET", pattern: "/api/gateway/*", handler: gateway, auth: "user" },
  { method: "POST", pattern: "/api/gateway/*", handler: gateway, auth: "user" },
  { method: "PUT", pattern: "/api/gateway/*", handler: gateway, auth: "user" },
  { method: "DELETE", pattern: "/api/gateway/*", handler: gateway, auth: "user" }
];

// src/index.ts
var ALL_ROUTES = [
  ...userRoutes,
  ...deviceRoutes,
  ...messageRoutes,
  ...firmwareRoutes,
  ...groupRoutes,
  ...tagRoutes,
  ...notificationRoutes,
  ...pluginRoutes,
  ...pushTaskRoutes,
  ...systemRoutes
];
var router = new Router().addAll(ALL_ROUTES);
var src_default = {
  async fetch(request, env2, _ctx) {
    const url = new URL(request.url);
    const origin = env2.CORS_ORIGIN || "*";
    if (request.method === "OPTIONS") {
      return preflight(origin);
    }
    if (url.pathname === "/" || url.pathname === "") {
      return ok({
        service: "InkClock API",
        version: "1.0.0",
        runtime: "Cloudflare Workers + D1",
        routes: ALL_ROUTES.length,
        env: env2.API_ENV ?? "unknown"
      });
    }
    const matched = router.match(request.method, url.pathname);
    if (!matched) {
      return fail(
        `\u63A5\u53E3\u4E0D\u5B58\u5728\uFF1A${request.method} ${url.pathname}`,
        404,
        "NOT_FOUND",
        origin
      );
    }
    const ctx = {
      req: request,
      env: env2,
      url,
      params: matched.params,
      query: url.searchParams
    };
    if (["POST", "PUT", "PATCH"].includes(request.method)) {
      try {
        const text = await request.text();
        if (text) {
          const ct = request.headers.get("Content-Type") ?? "";
          ctx.body = ct.includes("application/json") ? JSON.parse(text) : Object.fromEntries(new URLSearchParams(text));
        } else {
          ctx.body = {};
        }
      } catch {
        return fail("\u8BF7\u6C42\u4F53\u683C\u5F0F\u9519\u8BEF\uFF0C\u9700\u4E3A\u5408\u6CD5 JSON", 400, "BAD_REQUEST", origin);
      }
    }
    const authResult = await authenticate(ctx, matched.route.auth ?? "none");
    if (!authResult.ok) {
      return fail(authResult.error ?? "\u672A\u6388\u6743", authResult.status ?? 401, "UNAUTHORIZED", origin);
    }
    ctx.user = authResult.user;
    try {
      const res = await matched.route.handler(ctx);
      return res;
    } catch (err) {
      const message = err instanceof Error ? err.message : String(err);
      console.error(`[${request.method} ${url.pathname}]`, err);
      return fail(`\u670D\u52A1\u5668\u5185\u90E8\u9519\u8BEF\uFF1A${message}`, 500, "INTERNAL_ERROR", origin);
    }
  },
  /** 定时任务：清理过期数据（配合 wrangler.toml 的 crons） */
  async scheduled(_event, env2, _ctx) {
    const { createDb: createDb2 } = await Promise.resolve().then(() => (init_db(), db_exports));
    const d = createDb2(env2.DB);
    await d.execute(`DELETE FROM system_logs WHERE created_at < datetime('now', '-30 days')`);
    await d.execute(
      `DELETE FROM messages WHERE is_read = 1 AND created_at < datetime('now', '-90 days')`
    );
    const threshold = Number(env2.DEVICE_ONLINE_THRESHOLD_SEC ?? "300");
    await d.execute(
      `UPDATE devices SET status = 0
        WHERE status = 1 AND last_seen IS NOT NULL
          AND datetime(last_seen) < datetime('now', '-' || ? || ' seconds')`,
      [threshold]
    );
  }
};
export {
  ALL_ROUTES,
  src_default as default,
  router
};
//# sourceMappingURL=index.js.map
