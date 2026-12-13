import { BrowserRouter } from 'react-router-dom';
import { useSnapshotStream } from '../hooks/useSnapshotStream';
import { CommandShell } from '../layouts/CommandShell';
import { AppProviders } from '../providers/AppProviders';
import { AppRoutes } from '../routes/AppRoutes';

function FireVisionWorkspace() {
  const { snapshot, warning, replayAdapter } = useSnapshotStream();

  return (
    <CommandShell snapshot={snapshot} gatewayWarning={warning}>
      <AppRoutes snapshot={snapshot} replayAdapter={replayAdapter} />
    </CommandShell>
  );
}

export function App() {
  return (
    <AppProviders>
      <BrowserRouter>
        <FireVisionWorkspace />
      </BrowserRouter>
    </AppProviders>
  );
}

export default App;
