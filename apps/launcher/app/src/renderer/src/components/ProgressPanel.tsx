import type { PatchProgress } from '../../../shared/types';
import { formatBytes, formatEta, formatSpeed } from '../format';

interface Props {
  progress: PatchProgress | null;
  idleText: string;
}

function pct(done: number, total: number): number {
  return total > 0 ? Math.min(100, Math.max(0, (done / total) * 100)) : 0;
}

export function ProgressPanel({ progress, idleText }: Props) {
  if (!progress || progress.phase === 'idle') {
    return (
      <div className="progress">
        <div className="progress-text">{idleText}</div>
        <div className="bar">
          <div className="bar-fill" style={{ width: '0%' }} />
        </div>
      </div>
    );
  }
  const total = pct(progress.bytesDone, progress.bytesTotal);
  const indeterminate = progress.bytesTotal === 0 && (progress.phase === 'manifest' || progress.phase === 'launching');
  const stats: string[] = [];
  if (progress.phase === 'downloading') {
    stats.push(`${formatBytes(progress.bytesDone)} / ${formatBytes(progress.bytesTotal)}`);
    const speed = formatSpeed(progress.bytesPerSecond);
    if (speed) stats.push(speed);
    const eta = formatEta(progress.etaSeconds);
    if (eta) stats.push(eta);
    stats.push(`file ${Math.min(progress.fileIndex + 1, progress.fileCount)} of ${progress.fileCount}`);
  } else if (progress.phase === 'hashing' && progress.bytesTotal > 0) {
    stats.push(`${formatBytes(progress.bytesDone)} / ${formatBytes(progress.bytesTotal)}`);
  }
  return (
    <div className="progress">
      <div className="progress-text">{progress.message}</div>
      <div className={`bar${indeterminate ? ' indeterminate' : ''}`}>
        <div className="bar-fill" style={{ width: indeterminate ? '35%' : `${total}%` }} />
      </div>
      {stats.length > 0 && <div className="progress-stats">{stats.join('  |  ')}</div>}
      {progress.phase === 'downloading' &&
        progress.files.map((f) => (
          <div className="file-row" key={f.path}>
            <span className="file-name" title={f.path}>
              {f.path}
            </span>
            <div className="bar small">
              <div className="bar-fill" style={{ width: `${pct(f.done, f.total)}%` }} />
            </div>
          </div>
        ))}
    </div>
  );
}
