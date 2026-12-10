import { useCallback, useEffect, useRef, useState } from 'react';
import type { ErrorView, PatchMode, PatchProgress, PatchSummary } from '../../shared/types';

export type PatchStage = 'idle' | 'checking' | 'ready' | 'needs-update' | 'working';

export interface PatchController {
  stage: PatchStage;
  progress: PatchProgress | null;
  pendingFiles: number;
  pendingBytes: number;
  error: string | null;
  notes: string[];
  check: () => Promise<void>;
  run: (mode: Exclude<PatchMode, 'check'>) => Promise<PatchSummary | null>;
  cancel: () => void;
}

/** Drives check / update / verify / play runs with live progress. `onError` lets the app react to dead sessions. */
export function usePatch(enabled: boolean, onError: (e: ErrorView) => void): PatchController {
  const [stage, setStage] = useState<PatchStage>('idle');
  const [progress, setProgress] = useState<PatchProgress | null>(null);
  const [pending, setPending] = useState({ files: 0, bytes: 0 });
  const [error, setError] = useState<string | null>(null);
  const [notes, setNotes] = useState<string[]>([]);
  const onErrorRef = useRef(onError);
  useEffect(() => {
    onErrorRef.current = onError;
  }, [onError]);

  useEffect(() => {
    if (!enabled) return;
    return window.launcher.onPatchProgress((p) => setProgress(p));
  }, [enabled]);

  const fail = useCallback((e: ErrorView) => {
    setError(e.message);
    onErrorRef.current(e);
  }, []);

  const check = useCallback(async () => {
    setStage('checking');
    setError(null);
    setNotes([]);
    setProgress(null);
    const res = await window.launcher.runPatch('check');
    if (!res.ok) {
      setStage('idle');
      fail(res.error);
      return;
    }
    const s = res.data;
    setPending({ files: s.pendingFiles, bytes: s.pendingBytes });
    setStage(s.cancelled ? 'idle' : s.pendingFiles > 0 ? 'needs-update' : 'ready');
  }, [fail]);

  const run = useCallback(
    async (mode: Exclude<PatchMode, 'check'>) => {
      setStage('working');
      setError(null);
      setNotes([]);
      setProgress(null);
      const res = await window.launcher.runPatch(mode);
      if (!res.ok) {
        setStage('idle');
        fail(res.error);
        return null;
      }
      const s = res.data;
      setNotes(s.messages);
      if (s.failed > 0) setError(`${s.failed} file(s) failed to download. Press Update to try again.`);
      setPending({ files: s.failed, bytes: 0 });
      setStage(s.cancelled ? 'idle' : s.failed > 0 ? 'needs-update' : 'ready');
      return s;
    },
    [fail],
  );

  const cancel = useCallback(() => {
    void window.launcher.cancelPatch();
  }, []);

  return {
    stage,
    progress,
    pendingFiles: pending.files,
    pendingBytes: pending.bytes,
    error,
    notes,
    check,
    run,
    cancel,
  };
}
