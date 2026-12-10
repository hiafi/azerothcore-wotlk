import type { InputHTMLAttributes } from 'react';

interface Props extends InputHTMLAttributes<HTMLInputElement> {
  label: string;
}

export function Field({ label, id, ...rest }: Props) {
  const fid = id ?? `f-${label.replace(/\W+/g, '-').toLowerCase()}`;
  return (
    <label className="field" htmlFor={fid}>
      <span>{label}</span>
      <input id={fid} spellCheck={false} autoComplete="off" {...rest} />
    </label>
  );
}
