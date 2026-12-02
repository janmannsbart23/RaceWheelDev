using System.Collections.Generic;

namespace RaceWheelConfigPlugin
{
    public class WheelSlot
    {
        public int Id;
        public string Label;

        public WheelSlot() { } // needed for JSON deserialization of freeform slot lists

        public WheelSlot(int id, string label)
        {
            Id = id;
            Label = label;
        }
    }

    public class WheelProfile
    {
        public string WheelId;
        public string Name;

        // Fixed: slots below are the whole story, wired to real firmware (currently only
        // BasicGT3). Freeform: no firmware wiring yet, slots are user-defined per project
        // (see RaceWheelProject.FreeformSlots) purely for planning marker positions.
        public bool Freeform;
        public List<WheelSlot> Slots = new List<WheelSlot>();

        // Filename suffix of an embedded resource under Assets/ used as the default photo
        // until the user picks their own (see RaceWheelSettingsControl.LoadEmbeddedImage).
        public string DefaultImageResourceSuffix;
    }

    public static class WheelProfiles
    {
        // Slot layout for BasicGT3 comes from the actual LED wiring in
        // wheels/BasicGT3/STM32/Core/Src/main.cpp - see the slot table in the project plan.
        // rightButtonsTop's LED index 0 is intentionally skipped: it's driven live by
        // pit-limiter telemetry and is not user-configurable.
        public static readonly List<WheelProfile> All = new List<WheelProfile>
        {
            new WheelProfile
            {
                WheelId = "basicgt3",
                Name = "BasicGT3",
                Freeform = false,
                Slots = new List<WheelSlot>
                {
                    new WheelSlot(0, "Links oben - 1"),
                    new WheelSlot(1, "Links oben - 2"),
                    new WheelSlot(2, "Links oben - 3"),
                    new WheelSlot(3, "Links unten"),
                    new WheelSlot(4, "Rechts oben - 1"),
                    new WheelSlot(5, "Rechts oben - 2"),
                    new WheelSlot(6, "Rechts unten"),
                    new WheelSlot(7, "Daumenencoder links"),
                    new WheelSlot(8, "Daumenencoder rechts"),
                },
            },
            new WheelProfile
            {
                WheelId = "advanceddisplaywheel",
                Name = "AdvancedDisplayWheel",
                Freeform = true,
                Slots = new List<WheelSlot>(),
                DefaultImageResourceSuffix = "advanceddisplaywheel.png",
            },
            new WheelProfile
            {
                // Standalone wireless touch display (general/firmware/wireless-display-ui /
                // WirelessDisplay_Radio) - presents itself to the dongle as a wheel over ESP-NOW,
                // no addressable LEDs, so no fixed slots - see Dashboard_Create() there for the
                // button numbers (50-53) it sends.
                WheelId = "wirelessdisplay",
                Name = "WirelessDisplay",
                Freeform = true,
                Slots = new List<WheelSlot>(),
            },
        };
    }
}
