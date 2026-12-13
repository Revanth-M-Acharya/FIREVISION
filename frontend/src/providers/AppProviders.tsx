import { Component, type ErrorInfo, type ReactNode, useEffect, useState } from 'react';
import { QueryClient, QueryClientProvider } from '@tanstack/react-query';
import { MotionConfig } from 'framer-motion';
import { useSettingsStore } from '../state/useSettingsStore';

interface ErrorBoundaryState {
  hasError: boolean;
  message: string;
}

class RootErrorBoundary extends Component<{ children: ReactNode }, ErrorBoundaryState> {
  state: ErrorBoundaryState = { hasError: false, message: '' };

  static getDerivedStateFromError(error: Error): ErrorBoundaryState {
    return { hasError: true, message: error.message };
  }

  override componentDidCatch(_error: Error, _info: ErrorInfo): void {
    // Handled via accessible UI fallback
  }

  override render() {
    if (this.state.hasError) {
      return (
        <div
          role="alert"
          className="m-6 rounded border border-fv-danger bg-fv-panel p-6 text-fv-text"
        >
          <h1 className="text-lg font-semibold text-fv-danger">Operator Interface Fault</h1>
          <p className="mt-2 text-sm text-fv-muted">{this.state.message}</p>
        </div>
      );
    }
    return this.props.children;
  }
}

export function AppProviders({ children }: { children: ReactNode }) {
  const [queryClient] = useState(
    () =>
      new QueryClient({
        defaultOptions: {
          queries: {
            retry: 0,
            refetchOnWindowFocus: false
          }
        }
      })
  );

  const themeMode = useSettingsStore((s) => s.themeMode);
  const reducedMotion = useSettingsStore((s) => s.reducedMotion);
  const fontScale = useSettingsStore((s) => s.fontScale);

  useEffect(() => {
    const root = document.documentElement;
    root.classList.remove('dark', 'high-contrast');
    root.classList.add(themeMode === 'high-contrast' ? 'high-contrast' : 'dark');
    root.style.fontSize = `${Math.round(fontScale * 100)}%`;
  }, [themeMode, fontScale]);

  return (
    <RootErrorBoundary>
      <QueryClientProvider client={queryClient}>
        <MotionConfig reducedMotion={reducedMotion ? 'always' : 'user'}>{children}</MotionConfig>
      </QueryClientProvider>
    </RootErrorBoundary>
  );
}
