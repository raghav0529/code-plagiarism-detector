import { useEffect, useState } from "react";

/** Loads once per mounted component; remount (a new key) to load something else. */
export function useLoad<T>(load: () => Promise<T>) {
  const [state, setState] = useState<{ data?: T; error?: string }>({});
  useEffect(() => {
    let live = true;
    load().then(
      (data) => live && setState({ data }),
      (error: Error) => live && setState({ error: error.message }),
    );
    return () => {
      live = false;
    };
    // `load` is a new function on every render, so it is deliberately not a dependency.
  }, []);
  return state;
}
