interface Props {
  title: string;
  version: string;
}

export function TitleBar({ title, version }: Props) {
  return (
    <header className="titlebar">
      <div className="titlebar-drag">
        <span className="brand">{title}</span>
        <span className="version">v{version}</span>
      </div>
      <button className="wbtn" aria-label="Minimize" onClick={() => void window.launcher.windowControl('minimize')}>
        &#8211;
      </button>
      <button className="wbtn close" aria-label="Close" onClick={() => void window.launcher.windowControl('close')}>
        &#10005;
      </button>
    </header>
  );
}
