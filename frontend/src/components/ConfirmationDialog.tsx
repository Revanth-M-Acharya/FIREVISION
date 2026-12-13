import { useEffect, useRef } from 'react';
import { useForm } from 'react-hook-form';
import { zodResolver } from '@hookform/resolvers/zod';
import { z } from 'zod';
import type { CommandRecommendation } from '../types/snapshot';

const DecisionFormSchema = z.object({
  reason: z.string().trim().min(5, 'Enter an operational rationale (min 5 characters).')
});

type DecisionFormValues = z.infer<typeof DecisionFormSchema>;

interface ConfirmationDialogProps {
  readonly recommendation: CommandRecommendation | null;
  readonly decisionKind: 'Approved' | 'Held' | 'Dismissed';
  readonly onCancel: () => void;
  readonly onConfirm: (
    recommendationId: number,
    decision: 'Approved' | 'Held' | 'Dismissed',
    reason: string
  ) => void;
}

export function ConfirmationDialog({
  recommendation,
  decisionKind,
  onCancel,
  onConfirm
}: ConfirmationDialogProps) {
  const dialogRef = useRef<HTMLDialogElement>(null);
  const {
    register,
    handleSubmit,
    reset,
    formState: { errors }
  } = useForm<DecisionFormValues>({
    resolver: zodResolver(DecisionFormSchema),
    defaultValues: { reason: '' }
  });

  useEffect(() => {
    const dlg = dialogRef.current;
    if (!dlg) {
      return;
    }
    if (recommendation && !dlg.open) {
      reset({ reason: '' });
      if (typeof dlg.showModal === 'function') {
        dlg.showModal();
      }
    } else if (!recommendation && dlg.open) {
      if (typeof dlg.close === 'function') {
        dlg.close();
      }
    }
  }, [recommendation, reset]);

  const submitHandler = handleSubmit((values) => {
    if (!recommendation) {
      return;
    }
    onConfirm(recommendation.id, decisionKind, values.reason);
  });

  return (
    <dialog
      ref={dialogRef}
      aria-labelledby="advisory-dialog-title"
      onCancel={(e) => {
        e.preventDefault();
        onCancel();
      }}
      className="w-full max-w-md rounded-lg border border-fv-border bg-fv-panel p-5 text-fv-text shadow-fv-elevated backdrop:bg-black/80"
    >
      {recommendation && (
        <form onSubmit={submitHandler} className="space-y-4">
          <h2 id="advisory-dialog-title" className="text-base font-semibold">
            Confirm Operator Advisory Action ({decisionKind})
          </h2>
          <p className="text-xs text-fv-muted">
            Advisory-only safety record: this logs operator intent and never automatically actuates
            hardware or overrides QNX services.
          </p>
          <div className="rounded border border-fv-border bg-fv-secondary p-3 text-xs">
            <p className="font-semibold text-fv-text">{recommendation.title}</p>
            <p className="mt-1 text-fv-muted">{recommendation.reason}</p>
          </div>

          <div>
            <label
              htmlFor="advisory-reason-input"
              className="block text-xs font-medium text-fv-text"
            >
              Operational Rationale (Required)
            </label>
            <textarea
              id="advisory-reason-input"
              rows={3}
              {...register('reason')}
              className="mt-1 w-full rounded border border-fv-border bg-fv-bg p-2 text-xs text-fv-text"
              placeholder="e.g., Confirmed smoke migration via thermal channel; sector team notified."
            />
            {errors.reason && (
              <p role="alert" className="mt-1 text-xs text-fv-danger">
                {errors.reason.message}
              </p>
            )}
          </div>

          <div className="flex justify-end gap-2">
            <button
              type="button"
              onClick={onCancel}
              className="min-h-[32px] rounded border border-fv-border bg-fv-secondary px-3 py-1.5 text-xs text-fv-text"
            >
              Cancel
            </button>
            <button
              type="submit"
              className="min-h-[32px] rounded bg-fv-primary px-3 py-1.5 text-xs font-semibold text-white"
            >
              Confirm {decisionKind}
            </button>
          </div>
        </form>
      )}
    </dialog>
  );
}
