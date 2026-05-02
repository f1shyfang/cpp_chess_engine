using System;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace ChessGUI
{
    /// <summary>
    /// Manages communication with the UCI chess engine via stdin/stdout
    /// </summary>
    public class UCIEngine
    {
        private Process _engineProcess;
        private StreamWriter _engineInput;
        private StreamReader _engineOutput;
        private bool _isReady;
        private bool _isInitialized;

        public event EventHandler<string> OutputReceived;
        public event EventHandler<string> BestMoveReceived;

        public UCIEngine(string enginePath)
        {
            _engineProcess = new Process
            {
                StartInfo = new ProcessStartInfo
                {
                    FileName = enginePath,
                    UseShellExecute = false,
                    RedirectStandardInput = true,
                    RedirectStandardOutput = true,
                    RedirectStandardError = false,
                    CreateNoWindow = true
                }
            };
            _isReady = false;
            _isInitialized = false;
        }

        /// <summary>
        /// Start the engine process
        /// </summary>
        public bool Start()
        {
            try
            {
                _engineProcess.Start();
                _engineInput = _engineProcess.StandardInput;
                _engineOutput = _engineProcess.StandardOutput;

                // Start reading output in background
                Task.Run(() => ReadEngineOutput());

                // Initialize UCI
                SendCommand("uci");
                Thread.Sleep(500); // Wait for initialization
                _isInitialized = true;
                return true;
            }
            catch (Exception ex)
            {
                MessageBox.Show($"Failed to start engine: {ex.Message}", "Engine Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return false;
            }
        }

        /// <summary>
        /// Send a command to the engine
        /// </summary>
        public void SendCommand(string command)
        {
            if (_engineInput != null && !_engineInput.BaseStream.CanWrite)
                return;

            try
            {
                _engineInput?.WriteLine(command);
                _engineInput?.Flush();
            }
            catch (Exception ex)
            {
                MessageBox.Show($"Failed to send command: {ex.Message}", "Engine Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        /// <summary>
        /// Set the position and get best move
        /// </summary>
        public void GetBestMove(string fen, int depth = 10, int timeMs = 5000)
        {
            SendCommand($"position fen {fen}");
            SendCommand($"go depth {depth} movetime {timeMs}");
        }

        /// <summary>
        /// Read engine output asynchronously
        /// </summary>
        private void ReadEngineOutput()
        {
            try
            {
                string line;
                while ((line = _engineOutput?.ReadLine()) != null)
                {
                    OutputReceived?.Invoke(this, line);

                    if (line.StartsWith("bestmove"))
                    {
                        BestMoveReceived?.Invoke(this, line);
                    }
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show($"Error reading engine output: {ex.Message}", "Engine Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        /// <summary>
        /// Stop the engine
        /// </summary>
        public void Stop()
        {
            try
            {
                if (_engineProcess != null && !_engineProcess.HasExited)
                {
                    SendCommand("quit");
                    _engineProcess.WaitForExit(2000);
                    if (!_engineProcess.HasExited)
                    {
                        _engineProcess.Kill();
                    }
                }
                _engineInput?.Dispose();
                _engineOutput?.Dispose();
                _engineProcess?.Dispose();
            }
            catch (Exception ex)
            {
                MessageBox.Show($"Error stopping engine: {ex.Message}", "Engine Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        public bool IsInitialized => _isInitialized;
    }
}
