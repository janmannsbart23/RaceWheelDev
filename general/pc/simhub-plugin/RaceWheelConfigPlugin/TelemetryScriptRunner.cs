using System;
using Jint;
using SimHub.Plugins;

namespace RaceWheelConfigPlugin
{
    // Runs the user-editable telemetry-building script through Jint - the same JS engine
    // SimHub's own "Custom Serial Device" screen uses - with the same $prop/blink/
    // timespantoseconds vocabulary, so an existing script can be pasted in unchanged. The
    // script does its own JSON.stringify(...) and returns the final wire string itself
    // (including its own line terminator), exactly like it did in that screen.
    public class TelemetryScriptRunner
    {
        private readonly Engine _engine;

        public string LastError { get; private set; }

        public TelemetryScriptRunner()
        {
            _engine = new Engine();
            _engine.SetValue("blink", new Func<bool, double, bool, bool>(Blink));
            _engine.SetValue("timespantoseconds", new Func<object, double>(TimeSpanToSeconds));
        }

        public string Run(string script, PluginManager pm)
        {
            try
            {
                _engine.SetValue("$prop", new Func<string, object>(name => GetProp(pm, name)));
                var wrapped = "(function(){\n" + script + "\n})()";
                var result = _engine.Evaluate(wrapped).ToObject();
                LastError = null;
                return result?.ToString();
            }
            catch (Exception ex)
            {
                LastError = ex.Message;
                return null;
            }
        }

        private static object GetProp(PluginManager pm, string name)
        {
            try { return pm.GetPropertyValue(name); }
            catch { return null; }
        }

        // Mirrors the old blink(value, intervalMs, seed) helper: toggles true/false every
        // intervalMs while active, stays false while inactive.
        private static bool Blink(bool active, double intervalMs, bool seed)
        {
            if (!active) return false;
            if (intervalMs <= 0) return active;
            return (Environment.TickCount / (int)intervalMs) % 2 == 0;
        }

        private static double TimeSpanToSeconds(object value)
        {
            if (value is TimeSpan ts) return ts.TotalSeconds;
            if (value == null) return 0;
            try { return Convert.ToDouble(value); }
            catch { return 0; }
        }
    }
}
