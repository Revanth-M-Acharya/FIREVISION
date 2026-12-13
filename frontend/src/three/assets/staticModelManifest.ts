/**
 * Verified catalog of 28 lightweight CC0 3D facility, medical, office, utility,
 * site infrastructure, and emergency vehicle GLB models stored under `/public/models/*.glb`.
 * Combined footprint: ~971 KB total across all 28 assets.
 */

export type StaticModelId =
  | 'firetruck'
  | 'ambulance'
  | 'van'
  | 'sedan'
  | 'generator'
  | 'hvac_chiller'
  | 'cooling_tower'
  | 'satellite_dish'
  | 'air_duct_elbow'
  | 'relay_panel'
  | 'command_console'
  | 'office_computer'
  | 'laptop'
  | 'office_desk'
  | 'office_chair'
  | 'storage_locker'
  | 'medical_bed'
  | 'medical_cart'
  | 'barrels_rail'
  | 'standpipe'
  | 'emergency_lamp'
  | 'door_frame'
  | 'security_gate'
  | 'fence_rail'
  | 'dumpster_container'
  | 'waste_bin'
  | 'potted_plant'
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
  van: {
    id: 'van',
    url: '/models/van.glb',
    label: 'Facility Support / Hazmat Van',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 129388,
    triangles: 2082,
    defaultScale: 1.6,
    groundOffsetY: 0.3
  },
  sedan: {
    id: 'sedan',
    url: '/models/sedan.glb',
    label: 'Staff Responder Sedan',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 127116,
    triangles: 2032,
    defaultScale: 1.5,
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
  cooling_tower: {
    id: 'cooling_tower',
    url: '/models/chimney_detailed.glb',
    label: 'Exhaust Stack & Cooling Tower',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 23584,
    triangles: 332,
    defaultScale: 1.55,
    groundOffsetY: 0
  },
  satellite_dish: {
    id: 'satellite_dish',
    url: '/models/satelliteDish_detailed.glb',
    label: 'Rooftop Emergency Comms Array',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 26180,
    triangles: 390,
    defaultScale: 2.0,
    groundOffsetY: 0
  },
  air_duct_elbow: {
    id: 'air_duct_elbow',
    url: '/models/pipe_cornerRound.glb',
    label: 'HVAC Ventilation Duct Elbow',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 20884,
    triangles: 352,
    defaultScale: 1.45,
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
  laptop: {
    id: 'laptop',
    url: '/models/laptop.glb',
    label: 'Field Diagnostics Terminal',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 6332,
    triangles: 68,
    defaultScale: 1.1,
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
  medical_cart: {
    id: 'medical_cart',
    url: '/models/bathroomCabinetDrawer.glb',
    label: 'Lab & Trauma Supply Cart',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 26924,
    triangles: 384,
    defaultScale: 1.75,
    groundOffsetY: -0.05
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
  security_gate: {
    id: 'security_gate',
    url: '/models/gate_complex.glb',
    label: 'Perimeter Security Access Portal',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 29868,
    triangles: 460,
    defaultScale: 2.2,
    groundOffsetY: 0
  },
  fence_rail: {
    id: 'fence_rail',
    url: '/models/rail_middle.glb',
    label: 'Security Perimeter Fence Section',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 4928,
    triangles: 46,
    defaultScale: 3.0,
    groundOffsetY: 0
  },
  dumpster_container: {
    id: 'dumpster_container',
    url: '/models/craft_cargoA.glb',
    label: 'Service Yard Waste / Storage Container',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 18980,
    triangles: 264,
    defaultScale: 1.45,
    groundOffsetY: 0
  },
  waste_bin: {
    id: 'waste_bin',
    url: '/models/trashcan.glb',
    label: 'Facility Refuse Bin',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 6572,
    triangles: 68,
    defaultScale: 1.35,
    groundOffsetY: 0
  },
  potted_plant: {
    id: 'potted_plant',
    url: '/models/pottedPlant.glb',
    label: 'Entrance & Lobby Planter',
    source: SOURCE_KENNEY,
    license: 'CC0-1.0',
    fileBytes: 7324,
    triangles: 60,
    defaultScale: 1.8,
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
