import { useEffect, useState } from 'react';
import { Terminal } from 'lucide-react';

const BOOT_SEQUENCE: readonly string[] = [
  'QNX SDP 8.0',
  'PROJECT FIREVISION',
  'Initializing Tactical Systems',
  'Loading Building Model',
  'Connecting Sensor Network',
  'Synchronizing StoryClock',
  'Loading Mission Assets',
  'System Ready'
];

const SESSION_BOOT_KEY = 'firevision_qnx_tablet_booted';

interface QnxBootOverlayProps {
  readonly forceShow?: boolean;
  readonly onComplete?: () => void;
}

export function QnxBootOverlay({ forceShow = false, onComplete }: QnxBootOverlayProps) {
  const alreadyBooted =
    !forceShow &&
    typeof window !== 'undefined' &&
    window.sessionStorage?.getItem(SESSION_BOOT_KEY) === '1';

  const [visible, setVisible] = useState(!alreadyBooted);
  const [stepIndex, setStepIndex] = useState(0);

  useEffect(() => {
    if (!visible) return;

    const timer = window.setInterval(() => {
      setStepIndex((prev) => {
        if (prev + 1 >= BOOT_SEQUENCE.length) {
          window.clearInterval(timer);
          window.sessionStorage?.setItem(SESSION_BOOT_KEY, '1');
          window.setTimeout(() => {
            setVisible(false);
            onComplete?.();
          }, 260);
          return prev;
        }
        return prev + 1;
      });
    }, 280);

    return () => {
      window.clearInterval(timer);
    };
  }, [visible, onComplete]);

  if (!visible) return null;

  const dismiss = () => {
    if (typeof window !== 'undefined') {
      window.sessionStorage?.setItem(SESSION_BOOT_KEY, '1');
    }
    setVisible(false);
    onComplete?.();
  };

  return (
    <div
      role="status"
      aria-live="polite"
      aria-label="QNX Terminal Boot Sequence"
      className="pointer-events-none fixed inset-0 z-40 flex items-center justify-center p-4"
    >
      <div className="pointer-events-auto w-full max-w-md rounded-sm border border-[#2b313d] bg-[#090b0f]/95 p-4 font-mono shadow-2xl">
        <div className="mb-2.5 flex items-center justify-between border-b border-[#1f242e] pb-1.5 text-[10px]">
          <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
            <Terminal className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
            QNX SDP 8.0 • FIELD TERMINAL INIT
          </div>
          <button
            type="button"
            onClick={dismiss}
            className="rounded-sm border border-[#2b313d] bg-[#14171f] px-2 py-0.5 text-[9px] text-gray-300 hover:border-blue-500 hover:text-white focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400"
          >
            Skip Boot
          </button>
        </div>

        <ol className="space-y-1 text-[10px]">
          {BOOT_SEQUENCE.map((line, i) => {
            const done = i < stepIndex;
            const current = i === stepIndex;
            return (
              <li
                key={line}
                className={`flex items-center justify-between ${
                  done ? 'text-emerald-300' : current ? 'font-bold text-white' : 'text-gray-600'
                }`}
              >
                <span>
                  {done ? '[OK]' : current ? '[..]' : '[  ]'} {line}
                </span>
                <span className="text-[8px] uppercase">
                  {done ? 'VERIFIED' : current ? 'ACTIVE' : 'QUEUED'}
                </span>
              </li>
            );
          })}
        </ol>

        <div className="mt-3 h-1 w-full overflow-hidden rounded-sm bg-[#1c222e]">
          <div
            className="h-full bg-emerald-500 transition-all duration-200"
            style={{
              width: `${Math.round(((stepIndex + 1) / BOOT_SEQUENCE.length) * 100)}%`
            }}
          />
        </div>
      </div>
    </div>
  );
}
