import { useCallback, useEffect, useMemo, useState } from 'react';
import { BOOT_TOTAL_DURATION_MS, evaluateBootTimeline } from './boot/BootAnimationController';
import type { BootMissionPackageInfo } from './boot/MissionPackageCard';
import { QnxBootSequence } from './boot/QnxBootSequence';
import { playTabletUiCue } from './tabletAudioCue';

const SESSION_BOOT_KEY = 'firevision_qnx_tablet_booted';

const DEFAULT_PACKAGE: BootMissionPackageInfo = {
  missionName: 'Fire in Battery Lab',
  threatLevel: 'HIGH',
  incidentType: 'Thermal Runaway',
  weather: '18°C • Clear • Wind 8 km/h NW',
  initialResponders: 14,
  buildingOccupancy: 24,
  durationEstimate: '02:30',
  primaryObjectives: ['Confirm incident & dispatch Alpha Team', 'Isolate power & suppress origin'],
  secondaryObjectives: ['Evacuate East Wing & protect adjacent racks']
};

interface QnxBootOverlayProps {
  readonly forceShow?: boolean;
  readonly audioEnabled?: boolean;
  readonly commanderName?: string;
  readonly missionPackage?: BootMissionPackageInfo;
  readonly onComplete?: () => void;
}

export function QnxBootOverlay({
  forceShow = false,
  audioEnabled = false,
  commanderName = 'Revanth Acharya',
  missionPackage = DEFAULT_PACKAGE,
  onComplete
}: QnxBootOverlayProps) {
  const alreadyBooted =
    !forceShow &&
    typeof window !== 'undefined' &&
    window.sessionStorage?.getItem(SESSION_BOOT_KEY) === '1';

  const [visible, setVisible] = useState(!alreadyBooted);
  const [elapsedMs, setElapsedMs] = useState(0);

  const finishBoot = useCallback(() => {
    if (typeof window !== 'undefined') {
      window.sessionStorage?.setItem(SESSION_BOOT_KEY, '1');
    }
    setVisible(false);
    playTabletUiCue('powerOn', audioEnabled);
    onComplete?.();
  }, [audioEnabled, onComplete]);

  // Single lightweight interval driving the deterministic boot timeline
  useEffect(() => {
    if (!visible) return;
    playTabletUiCue('bootHum', audioEnabled);

    const start = Date.now();
    const timer = window.setInterval(() => {
      const next = Date.now() - start;
      setElapsedMs(next);
      if (next >= BOOT_TOTAL_DURATION_MS) {
        window.clearInterval(timer);
        finishBoot();
      }
    }, 80);

    return () => window.clearInterval(timer);
  }, [visible, audioEnabled, finishBoot]);

  // Keyboard shortcuts: Escape or Space skips boot sequence cleanly
  useEffect(() => {
    if (!visible) return;
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape' || e.code === 'Space' || e.key === ' ') {
        e.preventDefault();
        finishBoot();
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [visible, finishBoot]);

  const timeline = useMemo(() => evaluateBootTimeline(elapsedMs), [elapsedMs]);

  if (!visible) return null;

  return (
    <QnxBootSequence
      timeline={timeline}
      commanderName={commanderName}
      missionPackage={missionPackage}
      onSkip={finishBoot}
    />
  );
}
