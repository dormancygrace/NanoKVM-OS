import { SparklesIcon } from 'lucide-react';

type MessageLoadingProps = {
  text: string;
};

export const MessageLoading = ({ text }: MessageLoadingProps) => (
  <div className="flex justify-start">
    <div className="border-tint/[0.06] bg-tint/[0.03] text-fg flex items-center gap-2.5 rounded-xl border px-3 py-2 text-[13px] shadow-sm backdrop-blur-sm">
      <SparklesIcon size={14} className="text-info animate-pulse" />
      <span className="animate-pulse font-medium tracking-wide">{text}</span>
      <div className="ml-0.5 flex items-center gap-1">
        {[0, 1, 2].map((i) => (
          <span
            key={i}
            className="bg-info/60 h-1 w-1 rounded-full"
            style={{
              animation: `agent-loading-bounce 1.4s ease-in-out ${i * 0.16}s infinite`
            }}
          />
        ))}
      </div>
    </div>
  </div>
);
