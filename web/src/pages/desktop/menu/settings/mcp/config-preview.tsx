import type { ReactNode } from 'react';

const codeSyntax =
  /^\[[\w.]+\]$|(?<key>"(?:\\.|[^"\\\n])*"(?=[ \t]*:)|\b[A-Za-z_]\w*(?=[ \t]*=))|(?<value>"(?:\\.|[^"\\\n])*")|\b(?:true|false|null)\b/gm;

type Props = {
  text: string;
};

export function ConfigPreview({ text }: Props) {
  const parts: ReactNode[] = [];
  let end = 0;
  for (const { 0: token, index, groups } of text.matchAll(codeSyntax)) {
    const color = groups?.key ? 'text-info' : groups?.value ? 'text-success' : 'text-warning';
    parts.push(
      text.slice(end, index),
      <span className={color} key={index}>
        {token}
      </span>
    );
    end = index + token.length;
  }
  parts.push(text.slice(end));

  return <code>{parts}</code>;
}
