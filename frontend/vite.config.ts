import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

export default defineConfig({
  plugins: [react()],
  resolve: {
    dedupe: ['three']
  },
  server: {
    host: '127.0.0.1',
    port: 5173,
    strictPort: false
  },
  build: {
    target: 'esnext',
    sourcemap: false,
    chunkSizeWarningLimit: 800,
    rollupOptions: {
      output: {
        manualChunks: {
          react_vendor: ['react', 'react-dom', 'react-router-dom'],
          three_core: ['three'],
          r3f_vendor: ['@react-three/fiber', '@react-three/drei', 'three-stdlib'],
          charts_vendor: ['recharts', '@tanstack/react-table'],
          framer_vendor: ['framer-motion']
        }
      }
    }
  }
});
