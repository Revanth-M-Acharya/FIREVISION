/**
 * Verified catalog of static CC0 3D equipment/staging assets stored under
 * `/public/models/*.glb`. Dynamic building geometry, fire, smoke, heatmaps,
 * sensors, routes, occupants, and responders remain 100% procedural.
 */

export interface StaticModelAssetSpec {
  id: 'firetruck' | 'ambulance' | 'generator' | 'relay_panel' | 'command_console' | 'safety_cone';
  url: string;
  label: string;
  source: string;
  license: 'CC0-1.0';
  fileBytes: number;
  triangles: number;
  defaultScale: number;
  groundOffsetY: number;
}

export const STATIC_MODEL_MANIFEST: Record<StaticModelAssetSpec['id'], StaticModelAssetSpec> = {
  firetruck: {
    id: 'firetruck',
    url: '/models/firetruck.glb',
    label: 'Fire Engine (Static Staging)',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 165872,
    triangles: 2767,
    defaultScale: 1.75,
    groundOffsetY: 0.3
  },
  ambulance: {
    id: 'ambulance',
    url: '/models/ambulance.glb',
    label: 'EMS Ambulance (Static Staging)',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 166104,
    triangles: 2804,
    defaultScale: 1.6,
    groundOffsetY: 0.3
  },
  generator: {
    id: 'generator',
    url: '/models/machine_generator.glb',
    label: 'HVAC / Backup Generator Unit',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 27384,
    triangles: 406,
    defaultScale: 2.2,
    groundOffsetY: 0
  },
  relay_panel: {
    id: 'relay_panel',
    url: '/models/machine_wireless.glb',
    label: 'Electrical / Fire Control Relay Cabinet',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 13596,
    triangles: 174,
    defaultScale: 1.75,
    groundOffsetY: 0
  },
  command_console: {
    id: 'command_console',
    url: '/models/desk_computerScreen.glb',
    label: 'Security & Fire Command Workstation',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 8768,
    triangles: 108,
    defaultScale: 1.5,
    groundOffsetY: 0
  },
  safety_cone: {
    id: 'safety_cone',
    url: '/models/cone.glb',
    label: 'Perimeter Exclusion Cone',
    source: 'Kenney CC0 Kit (Kenney-CCO/Kenney-CCO.glb)',
    license: 'CC0-1.0',
    fileBytes: 23224,
    triangles: 172,
    defaultScale: 1.15,
    groundOffsetY: 0
  }
};
