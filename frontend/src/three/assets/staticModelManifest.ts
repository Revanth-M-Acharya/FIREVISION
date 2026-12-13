/**
 * Verified catalog of 16 lightweight CC0 3D facility, medical, office,
 * utility, and emergency staging GLB models stored under `/public/models/*.glb`.
 * Total disk footprint: ~552.8 KB across all assets.
 */

export type StaticModelId =
  | 'firetruck'
  | 'ambulance'
  | 'generator'
  | 'hvac_chiller'
  | 'relay_panel'
  | 'command_console'
  | 'office_computer'
  | 'office_desk'
  | 'office_chair'
  | 'storage_locker'
  | 'medical_bed'
  | 'barrels_rail'
  | 'standpipe'
  | 'emergency_lamp'
  | 'door_frame'
  | 'safety_cone';

export interface StaticModelAssetSpec {
  id: StaticModelId;
  url: string;
  label: string;
  source: string;
  license: 'CC0-1.0';
  fileBytes: number;
  triangles: number;
  defaultScale: number;
  groundOffsetY: number;
}

const SOURCE_KENNEY = 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)';

export const STATIC_MODEL_MANIFEST: Record<StaticModelId, StaticModelAssetSpec> = {
  firetruck: {
    id: 'firetruck',
    url: '/models/firetruck.glb',
    label: 'Fire Engine (Staging Bay)',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 165872,
    triangles: 2767,
    defaultScale: 1.75,
    groundOffsetY: 0.3
  },
  ambulance: {
    id: 'ambulance',
    url: '/models/ambulance.glb',
    label: 'EMS Ambulance (Staging Bay)',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 166104,
    triangles: 2804,
    defaultScale: 1.6,
    groundOffsetY: 0.3
  },
  generator: {
    id: 'generator',
    url: '/models/machine_generator.glb',
    label: 'Backup Generator Unit',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 27384,
    triangles: 406,
    defaultScale: 2.2,
    groundOffsetY: 0
  },
  hvac_chiller: {
    id: 'hvac_chiller',
    url: '/models/machine_generatorLarge.glb',
    label: 'Rooftop HVAC Chiller Unit',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 10420,
    triangles: 126,
    defaultScale: 2.0,
    groundOffsetY: 0
  },
  relay_panel: {
    id: 'relay_panel',
    url: '/models/machine_wireless.glb',
    label: 'Electrical / Fire Control Cabinet',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 13596,
    triangles: 174,
    defaultScale: 1.75,
    groundOffsetY: 0
  },
  command_console: {
    id: 'command_console',
    url: '/models/desk_computerScreen.glb',
    label: 'Command Console Workstation',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 8768,
    triangles: 108,
    defaultScale: 1.5,
    groundOffsetY: 0
  },
  office_computer: {
    id: 'office_computer',
    url: '/models/desk_computer.glb',
    label: 'Operations Terminal Monitor',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 7712,
    triangles: 88,
    defaultScale: 1.5,
    groundOffsetY: 0
  },
  office_desk: {
    id: 'office_desk',
    url: '/models/desk.glb',
    label: 'Facility Desk',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 14080,
    triangles: 198,
    defaultScale: 2.0,
    groundOffsetY: 0
  },
  office_chair: {
    id: 'office_chair',
    url: '/models/chairDesk.glb',
    label: 'Operator Chair',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 36652,
    triangles: 588,
    defaultScale: 1.6,
    groundOffsetY: 0
  },
  storage_locker: {
    id: 'storage_locker',
    url: '/models/bookcaseClosedDoors.glb',
    label: 'Server Rack / Storage Cabinet',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 21328,
    triangles: 296,
    defaultScale: 2.2,
    groundOffsetY: 0
  },
  medical_bed: {
    id: 'medical_bed',
    url: '/models/bedSingle.glb',
    label: 'Triage / Medical Bay Bed',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 18644,
    triangles: 214,
    defaultScale: 1.25,
    groundOffsetY: 0
  },
  barrels_rail: {
    id: 'barrels_rail',
    url: '/models/barrels_rail.glb',
    label: 'Coolant Drum Bank & Guardrail',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 23908,
    triangles: 316,
    defaultScale: 1.8,
    groundOffsetY: 0
  },
  standpipe: {
    id: 'standpipe',
    url: '/models/pipe_straight.glb',
    label: 'Industrial Fire Riser Pipe',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 6952,
    triangles: 80,
    defaultScale: 1.4,
    groundOffsetY: 0
  },
  emergency_lamp: {
    id: 'emergency_lamp',
    url: '/models/lampWall.glb',
    label: 'Bulkhead Emergency Fixture',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 4932,
    triangles: 42,
    defaultScale: 1.4,
    groundOffsetY: 0
  },
  door_frame: {
    id: 'door_frame',
    url: '/models/doorwayOpen.glb',
    label: 'Architectural Doorway Frame',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 2940,
    triangles: 28,
    defaultScale: 2.1,
    groundOffsetY: 0
  },
  safety_cone: {
    id: 'safety_cone',
    url: '/models/cone.glb',
    label: 'Perimeter Exclusion Cone',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 23224,
    triangles: 172,
    defaultScale: 1.15,
    groundOffsetY: 0
  }
};
