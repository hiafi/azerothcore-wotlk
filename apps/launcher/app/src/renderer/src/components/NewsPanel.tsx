import type { StatusView } from '../../../shared/types';
import { formatDate } from '../format';

interface Props {
  status: StatusView | null;
}

export function NewsPanel({ status }: Props) {
  const news = status?.news ?? [];
  return (
    <section className="panel news">
      <h2>News</h2>
      {news.length === 0 && <p className="muted">No news right now.</p>}
      {news.map((n, i) => (
        <article key={i}>
          {n.title && <h3>{n.title}</h3>}
          {n.date && <time>{formatDate(n.date)}</time>}
          <p>{n.body}</p>
        </article>
      ))}
    </section>
  );
}
