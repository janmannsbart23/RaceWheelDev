using System.Collections.Generic;

namespace RaceWheelConfigPlugin
{
    public class MarkerState
    {
        // Pixel position within the fixed-size photo box in RaceWheelSettingsControl.
        public double X;
        public double Y;
        public bool HasColor;
        public byte R = 255;
        public byte G = 255;
        public byte B = 255;

        // Optional: which raw gamepad button (1-60, 0 = none) this marker's LED physically
        // sits next to. There is no fixed mapping in firmware between LED slots (outputs) and
        // encoder buttons (inputs) - the user assigns this themselves, per marker, since only
        // they know the physical wiring. When set and that button is currently pressed (see
        // RaceWheelPlugin.ButtonMask), the marker gets a red "pressed" ring drawn around it.
        public int WatchButtonId;
    }

    // Persisted per wheel via RaceWheelPlugin.LoadProject/SaveProject (SimHub's common
    // plugin-settings storage - see this.ReadCommonSettings/SaveCommonSettings).
    public class RaceWheelProject
    {
        // Absolute path to a user-picked photo. Null => fall back to the profile's embedded
        // default image (if any); never written here just for displaying that fallback.
        public string PhotoPath;

        public Dictionary<int, MarkerState> Markers = new Dictionary<int, MarkerState>();

        // Only used for freeform profiles - the user-managed slot list lives in the project,
        // not the profile, since there's no fixed firmware wiring to anchor it to.
        public List<WheelSlot> FreeformSlots = new List<WheelSlot>();
        public int NextFreeformId;
    }
}
