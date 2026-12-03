import React from "react";
import ReactDOM from "react-dom/client";
import App from "./App";
import "./styles.css";
import { getLanguage, setLanguage } from "./i18n";
import { initTheme } from "./theme";
import { LANGUAGES, type Language } from "./languages";

initTheme();

const requested = new URLSearchParams(location.search).get("lang");
if (requested && LANGUAGES.some((item) => item.code === requested)) setLanguage(requested as Language);
document.documentElement.lang = getLanguage();

ReactDOM.createRoot(document.getElementById("root")!).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>,
);
