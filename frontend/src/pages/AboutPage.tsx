import { Info, Layers } from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import type { DigitalTwinSnapshot } from '../types/snapshot';

export default function AboutPage({ snapshot }: { readonly snapshot: DigitalTwinSnapshot }) {
  return (
    <div className="mx-auto max-w-3xl space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <h1 className="flex items-center gap-2 text-base font-semibold text-fv-text">
          <Info className="h-4 w-4 text-fv-primary" aria-hidden="true" />
          About FireVision Operator Platform
        </h1>
        <StatusBadge tone="primary" label="Phase 7 Complete (Three.js Procedural Edition)" />
      </div>

      <section className="space-y-3 rounded border border-fv-border bg-fv-panel p-5 text-xs leading-relaxed">
        <h2 className="text-sm font-semibold text-fv-text">
          Safety-Critical Emergency Intelligence Platform for QNX SDP 8.0
        </h2>
        <p className="text-fv-muted">
          FireVision unifies QNX Neutrino real-time building state management, multi-sensor fusion,
          predictive hazard modeling, an autonomous mission planning DAG, and a zero-asset
          procedural Three.js Digital Twin frontend.
        </p>
        <div className="rounded border border-fv-border bg-fv-secondary/50 p-3">
          <h3 className="flex items-center gap-1.5 font-semibold text-fv-text">
            <Layers className="h-3.5 w-3.5 text-fv-warning" aria-hidden="true" />
            Strict Architectural Contract
          </h3>
          <ul className="mt-2 list-disc space-y-1 pl-5 text-fv-muted">
            <li>
              Software-only simulation &amp; QNX decision support — zero physical IoT/ESP32 hardware
              dependencies.
            </li>
            <li>
              100% procedural Three.js building, responders, victims, sensors, routes, fire, smoke,
              heat maps, and gas clouds.
            </li>
            <li>
              Active Snapshot Contract Version:{' '}
              <span className="font-mono text-fv-text">{snapshot.versions.contractVersion}</span>
            </li>
          </ul>
        </div>
      </section>
    </div>
  );
}
