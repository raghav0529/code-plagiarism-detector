import { useEffect, useState } from "react";
import { Home } from "./Home";
import { PairView } from "./PairView";
import { Results } from "./Results";
import { parseRoute } from "./logic";

export function App() {
  const [route, setRoute] = useState(() => parseRoute(location.hash));

  useEffect(() => {
    const onChange = () => {
      setRoute(parseRoute(location.hash));
      window.scrollTo(0, 0);
    };
    window.addEventListener("hashchange", onChange);
    return () => window.removeEventListener("hashchange", onChange);
  }, []);

  return (
    <>
      <header className="bar">
        <a href="#/" className="brand">
          Code plagiarism detector
        </a>
      </header>
      <main className={route.view === "pair" ? "page wide" : "page"}>
        {route.view === "home" && <Home />}
        {route.view === "results" && <Results key={route.id} id={route.id} />}
        {route.view === "pair" && <PairView key={`${route.id}-${route.rank}`} id={route.id} rank={route.rank} />}
      </main>
    </>
  );
}
