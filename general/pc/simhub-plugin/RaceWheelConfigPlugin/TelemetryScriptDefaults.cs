namespace RaceWheelConfigPlugin
{
    // The exact script from SimHub's old "Custom Serial Device" screen, used as the initial
    // value and as the "reset to default" target in the plugin's script editor.
    public static class TelemetryScriptDefaults
    {
        public const string Default = @"
const data = {
  rpm: parseInt(Math.round($prop('CarSettings_CurrentDisplayedRPMPercent'))),
  speed: parseInt(Math.round($prop('SpeedKmh'))),
  limiter: blink( Boolean($prop('PitLimiterOn')), 250, Boolean($prop('PitLimiterOn'))),
  gear: $prop('Gear'),

  f_black : parseInt($prop('Flag_Black')),
  f_blue : parseInt($prop('Flag_Blue')),
  f_checkered : parseInt($prop('Flag_Checkered')),
  f_green : parseInt($prop('Flag_Green')),
  f_white : parseInt($prop('Flag_White')),
  f_yellow : parseInt($prop('Flag_Yellow')),

  absActive: parseInt($prop('ABSActive')),
  absLevel: parseInt($prop('ABSLevel')),
  tcActive: parseInt($prop('TCActive')),
  tcLevel: parseInt($prop('TCLevel')),
  bbalLevel: parseInt($prop('BrakeBias')),

  tireFLpres: parseFloat($prop('TyrePressureFrontLeft')),
  tireFRpres: parseFloat($prop('TyrePressureFrontRight')),
  tireRLpres: parseFloat($prop('TyrePressureRearLeft')),
  tireRRpres: parseFloat($prop('TyrePressureRearRight')),

  brakeFLtmp: parseFloat($prop('BrakeTemperatureFrontLeft')),
  brakeFRtmp: parseFloat($prop('BrakeTemperatureFrontRight')),
  brakeRLtmp: parseFloat($prop('BrakeTemperatureRearLeft')),
  brakeRRtmp: parseFloat($prop('BrakeTemperatureRearRight')),

  fuelRemainingLaps: parseFloat($prop('DataCorePlugin.Computed.Fuel_RemainingLaps')),
  fuelLiters: parseFloat($prop('Fuel')),
  position: parseInt($prop('Position')),
  lap: parseInt($prop('CurrentLap')),
  timeDelta: parseFloat($prop('PersistantTrackerPlugin.SessionBestLiveDeltaSeconds')),
  engineMap: parseInt($prop('EngineMap')),
  brakePres: parseInt($prop('Brake')),
  throtPres: parseInt($prop('Throttle')),

  timeLastLap: parseFloat(timespantoseconds($prop('LastLapTime'))),


  timeFastestLap: parseFloat(timespantoseconds($prop('BestLapTime'))),
  rpmAbs: parseFloat(Math.round($prop('Rpms'))),
  airTemp: parseFloat($prop('AirTemperature')),
  roadTemp: parseFloat(  $prop('RoadTemperature')),
  isInPitLane: Boolean($prop('IsInPitLane')),
  pitSpeedLimit: parseFloat($prop('PitSpeedLimit'))
};



// Konvertiere das Objekt in eine JSON-Zeichenkette
const jsonString = JSON.stringify(data);

// Gib die JSON-Zeichenkette zurück
return jsonString+'\r\n';
";
    }
}
